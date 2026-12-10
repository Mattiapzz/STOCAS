#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

#include <eval_core/cse.hh>

namespace eval_core {

namespace {

using atom_core::AtomTag;
using atom_core::AtomView;
using symbol_table::Symbol;

// Symbol has no operator< - same ordering trick duplicated in every module
// that needs an ordered Symbol container (calculus_core, pattern_core,
// eval_core's own interpreter.cc); not shared across translation units.
struct SymbolIdLess {
  [[nodiscard]] bool operator()(const Symbol& lhs, const Symbol& rhs) const noexcept {
    return lhs.id() < rhs.id();
  }
};

using SlotMap = std::map<Symbol, std::size_t, SymbolIdLess>;

// AtomView keys, hashed/compared structurally (AtomView::structural_hash()/
// operator==) rather than by a raw arena index - this needs nothing beyond
// what M3-T1's public AtomView API already exposes, so the CSE pass doesn't
// depend on any other in-flight atom_core change.
struct AtomViewHash {
  [[nodiscard]] std::size_t operator()(const AtomView& view) const noexcept {
    return view.structural_hash();
  }
};
struct AtomViewEqual {
  [[nodiscard]] bool operator()(const AtomView& lhs, const AtomView& rhs) const {
    return lhs == rhs;
  }
};
using VisitCounts = std::unordered_map<AtomView, int, AtomViewHash, AtomViewEqual>;
using CachedSlots = std::unordered_map<AtomView, std::size_t, AtomViewHash, AtomViewEqual>;

[[nodiscard]] bool is_leaf(AtomTag tag) {
  return tag == AtomTag::Num || tag == AtomTag::Var;
}

void count_visits(AtomView node, VisitCounts& counts) {
  ++counts[node];
  for (std::size_t i = 0; i < node.child_count(); ++i) {
    count_visits(node.child(i), counts);
  }
}

void compile_cse_node(AtomView node,
                      std::vector<Instruction>& instructions,
                      const SlotMap& var_slots,
                      const VisitCounts& visit_counts,
                      CachedSlots& cached_slots,
                      std::size_t& next_slot) {
  const bool cacheable = !is_leaf(node.tag());

  if (cacheable) {
    const auto cached = cached_slots.find(node);
    if (cached != cached_slots.end()) {
      Instruction instr;
      instr.op = OpCode::LoadSlot;
      instr.slot = cached->second;
      instructions.push_back(std::move(instr));
      return;
    }
  }

  switch (node.tag()) {
    case AtomTag::Num: {
      Instruction instr;
      instr.op = OpCode::PushConst;
      instr.constant = node.as_num().to_double();
      instructions.push_back(std::move(instr));
      break;
    }
    case AtomTag::Var: {
      const Symbol symbol = node.as_var();
      const auto it = var_slots.find(symbol);
      if (it == var_slots.end()) {
        throw std::invalid_argument("eval_core::compile_with_cse: unbound variable '" +
                                    symbol_table::symbol_name(symbol) + "'");
      }
      Instruction instr;
      instr.op = OpCode::LoadVar;
      instr.slot = it->second;
      instructions.push_back(std::move(instr));
      break;
    }
    case AtomTag::Add:
    case AtomTag::Mul: {
      const std::size_t count = node.child_count();
      const OpCode op = node.tag() == AtomTag::Add ? OpCode::Add : OpCode::Mul;
      compile_cse_node(
          node.child(0), instructions, var_slots, visit_counts, cached_slots, next_slot);
      for (std::size_t i = 1; i < count; ++i) {
        compile_cse_node(
            node.child(i), instructions, var_slots, visit_counts, cached_slots, next_slot);
        Instruction instr;
        instr.op = op;
        instructions.push_back(instr);
      }
      break;
    }
    case AtomTag::Pow: {
      compile_cse_node(
          node.child(0), instructions, var_slots, visit_counts, cached_slots, next_slot);
      compile_cse_node(
          node.child(1), instructions, var_slots, visit_counts, cached_slots, next_slot);
      Instruction instr;
      instr.op = OpCode::Pow;
      instructions.push_back(instr);
      break;
    }
    case AtomTag::Fun: {
      if (node.child_count() != 1) {
        throw std::invalid_argument(
            "eval_core::compile_with_cse: only unary Fun calls are supported");
      }
      const Symbol head = node.function_head();
      const std::optional<std::function<double(double)>> fn = lookup_builtin_function(head);
      if (!fn.has_value()) {
        throw std::invalid_argument(
            "eval_core::compile_with_cse: no builtin registered for function '" +
            symbol_table::symbol_name(head) + "'");
      }
      compile_cse_node(
          node.child(0), instructions, var_slots, visit_counts, cached_slots, next_slot);
      Instruction instr;
      instr.op = OpCode::Call1;
      instr.unary_fn = *fn;
      instr.function_name = symbol_table::symbol_name(head);
      instructions.push_back(std::move(instr));
      break;
    }
  }

  if (cacheable) {
    const auto count_it = visit_counts.find(node);
    if (count_it != visit_counts.end() && count_it->second > 1) {
      const std::size_t slot = next_slot++;
      cached_slots[node] = slot;
      Instruction instr;
      instr.op = OpCode::StoreSlot;
      instr.slot = slot;
      instructions.push_back(std::move(instr));
    }
  }
}

} // namespace

Program compile_with_cse(AtomView expr, std::vector<Symbol> variables) {
  SlotMap var_slots;
  for (std::size_t i = 0; i < variables.size(); ++i) {
    var_slots.emplace(variables[i], i);
  }

  VisitCounts visit_counts;
  count_visits(expr, visit_counts);

  std::vector<Instruction> instructions;
  CachedSlots cached_slots;
  std::size_t next_slot = 0;
  compile_cse_node(expr, instructions, var_slots, visit_counts, cached_slots, next_slot);

  Program program;
  program.instructions_ = std::move(instructions);
  program.variables_ = std::move(variables);
  program.num_slots_ = next_slot;
  return program;
}

} // namespace eval_core
