from fractions import Fraction

import pytest
from tensor_core import (
    FiniteFieldMatrix,
    Matrix,
    TensorCoreDomainError,
    TensorCoreInvalidArgumentError,
    TensorCoreOutOfRangeError,
)


def test_create_zero_matrix() -> None:
    m = Matrix(2, 3)
    assert m.num_rows == 2
    assert m.num_cols == 3
    assert m.get(0, 0) == Fraction(0)
    assert m.get(1, 2) == Fraction(0)


def test_set_and_get_fraction() -> None:
    m = Matrix(1, 1)
    m.set(0, 0, (1, 3))
    assert m.get(0, 0) == Fraction(1, 3)

    m.set(0, 0, Fraction(2, 5))
    assert m.get(0, 0) == Fraction(2, 5)

    m.set(0, 0, 7)
    assert m.get(0, 0) == Fraction(7)


def test_out_of_range_raises() -> None:
    m = Matrix(2, 2)
    with pytest.raises(TensorCoreOutOfRangeError):
        m.get(5, 0)


def test_rank_of_identity_like_matrix() -> None:
    m = Matrix(2, 2)
    m.set(0, 0, 1)
    m.set(1, 1, 1)
    assert m.rank() == 2


def test_rank_of_singular_matrix() -> None:
    m = Matrix(2, 2)
    m.set(0, 0, 1)
    m.set(0, 1, 2)
    m.set(1, 0, 2)
    m.set(1, 1, 4)
    assert m.rank() == 1


def test_solve_linear_system() -> None:
    # [[2, 1], [1, 1]] * x = [[5], [3]]  =>  x = [[2], [1]]
    coefficients = Matrix(2, 2)
    coefficients.set(0, 0, 2)
    coefficients.set(0, 1, 1)
    coefficients.set(1, 0, 1)
    coefficients.set(1, 1, 1)

    rhs = Matrix(2, 1)
    rhs.set(0, 0, 5)
    rhs.set(1, 0, 3)

    solution = coefficients.solve(rhs)
    assert solution.num_rows == 2
    assert solution.num_cols == 1
    assert solution.get(0, 0) == Fraction(2)
    assert solution.get(1, 0) == Fraction(1)


def test_solve_singular_raises_domain_error() -> None:
    coefficients = Matrix(2, 2)
    coefficients.set(0, 0, 1)
    coefficients.set(0, 1, 2)
    coefficients.set(1, 0, 2)
    coefficients.set(1, 1, 4)

    rhs = Matrix(2, 1)
    rhs.set(0, 0, 1)
    rhs.set(1, 0, 1)

    with pytest.raises(TensorCoreDomainError):
        coefficients.solve(rhs)


def test_solve_shape_mismatch_raises_invalid_argument() -> None:
    coefficients = Matrix(2, 3)
    rhs = Matrix(2, 1)
    with pytest.raises(TensorCoreInvalidArgumentError):
        coefficients.solve(rhs)


def test_set_zero_denominator_raises_invalid_argument() -> None:
    m = Matrix(1, 1)
    with pytest.raises(TensorCoreInvalidArgumentError):
        m.set(0, 0, (1, 0))


def test_ff_matrix_create_and_shape() -> None:
    m = FiniteFieldMatrix(7, 2, 3)
    assert m.num_rows == 2
    assert m.num_cols == 3
    assert m.get(0, 0) == 0


def test_ff_matrix_set_reduces_mod_modulus() -> None:
    m = FiniteFieldMatrix(7, 1, 1)
    m.set(0, 0, 16)  # 16 mod 7 == 2
    assert m.get(0, 0) == 2


def test_ff_matrix_rank() -> None:
    identity_like = FiniteFieldMatrix(7, 2, 2)
    identity_like.set(0, 0, 1)
    identity_like.set(1, 1, 1)
    assert identity_like.rank() == 2

    singular = FiniteFieldMatrix(7, 2, 2)
    singular.set(0, 0, 1)
    singular.set(0, 1, 2)
    singular.set(1, 0, 2)
    singular.set(1, 1, 4)
    assert singular.rank() == 1


def test_ff_matrix_solve_matches_the_same_system_over_q() -> None:
    # Same system as test_solve_linear_system, over Z/7Z instead of Q - the
    # (small, positive) solution is identical either way.
    coefficients = FiniteFieldMatrix(7, 2, 2)
    coefficients.set(0, 0, 2)
    coefficients.set(0, 1, 1)
    coefficients.set(1, 0, 1)
    coefficients.set(1, 1, 1)

    rhs = FiniteFieldMatrix(7, 2, 1)
    rhs.set(0, 0, 5)
    rhs.set(1, 0, 3)

    solution = coefficients.solve(rhs)
    assert solution.get(0, 0) == 2
    assert solution.get(1, 0) == 1


def test_ff_matrix_solve_singular_raises_domain_error() -> None:
    coefficients = FiniteFieldMatrix(7, 2, 2)
    coefficients.set(0, 0, 1)
    coefficients.set(0, 1, 2)
    coefficients.set(1, 0, 2)
    coefficients.set(1, 1, 4)

    rhs = FiniteFieldMatrix(7, 2, 1)
    rhs.set(0, 0, 1)
    rhs.set(1, 0, 1)

    with pytest.raises(TensorCoreDomainError):
        coefficients.solve(rhs)


def test_ff_matrix_solve_rejects_mismatched_modulus() -> None:
    coefficients = FiniteFieldMatrix(7, 1, 1)
    coefficients.set(0, 0, 1)
    rhs = FiniteFieldMatrix(11, 1, 1)
    rhs.set(0, 0, 1)
    with pytest.raises(TensorCoreInvalidArgumentError):
        coefficients.solve(rhs)


def test_ff_matrix_out_of_range_raises() -> None:
    m = FiniteFieldMatrix(7, 2, 2)
    with pytest.raises(TensorCoreOutOfRangeError):
        m.get(5, 0)
