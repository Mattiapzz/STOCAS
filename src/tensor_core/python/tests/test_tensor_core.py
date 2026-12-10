from fractions import Fraction

import pytest
from tensor_core import Matrix, TensorCoreDomainError, TensorCoreInvalidArgumentError, TensorCoreOutOfRangeError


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
