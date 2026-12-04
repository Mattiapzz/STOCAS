#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include <stream_core/parallel_stream.hh>
#include <stream_core/term_streamer.hh>

namespace stream_core {

namespace {

using atom_core::Atom;
using atom_core::AtomStore;

// Owns exactly one term's arena - never touched by more than one thread at
// a time (handed off whole between the reader, the queue, and whichever
// worker pops it).
struct WorkItem {
  std::unique_ptr<AtomStore> store;
  Atom term;
};

} // namespace

ParallelMapStats parallel_map(const std::filesystem::path& input_path,
                              const std::filesystem::path& output_path,
                              const MapFunction& transform,
                              std::size_t num_threads,
                              std::size_t max_in_flight) {
  if (num_threads == 0) {
    throw std::invalid_argument("stream_core::parallel_map: num_threads must be nonzero");
  }
  if (max_in_flight == 0) {
    throw std::invalid_argument("stream_core::parallel_map: max_in_flight must be nonzero");
  }

  std::queue<WorkItem> queue;
  std::mutex queue_mutex;
  std::condition_variable queue_not_full;
  std::condition_variable queue_not_empty;
  bool reading_done = false;
  std::size_t peak_queue_size = 0;

  TermWriter writer(output_path);
  std::mutex writer_mutex;
  std::size_t terms_processed = 0;
  std::mutex stats_mutex;

  std::vector<std::thread> workers;
  workers.reserve(num_threads);
  for (std::size_t i = 0; i < num_threads; ++i) {
    workers.emplace_back([&] {
      while (true) {
        std::optional<WorkItem> item;
        {
          std::unique_lock lock(queue_mutex);
          queue_not_empty.wait(lock, [&] { return !queue.empty() || reading_done; });
          if (queue.empty()) {
            return; // reading_done and nothing left to process.
          }
          item.emplace(std::move(queue.front()));
          queue.pop();
        }
        queue_not_full.notify_one();

        Atom result = transform(*item->store, item->term.view());
        {
          const std::lock_guard<std::mutex> writer_lock(writer_mutex);
          writer.write(result.view());
        }
        {
          const std::lock_guard<std::mutex> stats_lock(stats_mutex);
          ++terms_processed;
        }
      }
    });
  }

  TermReader reader(input_path);
  while (true) {
    auto item_store = std::make_unique<AtomStore>();
    std::optional<Atom> term = reader.next(*item_store);
    if (!term.has_value()) {
      break;
    }
    WorkItem item{std::move(item_store), *term};
    {
      std::unique_lock lock(queue_mutex);
      queue_not_full.wait(lock, [&] { return queue.size() < max_in_flight; });
      queue.push(std::move(item));
      peak_queue_size = std::max(peak_queue_size, queue.size());
    }
    queue_not_empty.notify_one();
  }
  {
    const std::lock_guard<std::mutex> lock(queue_mutex);
    reading_done = true;
  }
  queue_not_empty.notify_all();

  for (std::thread& worker : workers) {
    worker.join();
  }

  return ParallelMapStats{terms_processed, peak_queue_size};
}

} // namespace stream_core
