#pragma once

// The math vocabulary of the engine: the vector, quaternion and matrix types of GLM under the names of the
// engine, and the operations the engine uses. Only this header and the private part of the core name GLM
// (INV-10, ADR 0033): the rest of the code writes nexum::core::Vec3 and the functions below. The operators
// (+, -, * and
// ==) are those of GLM and need no name.
//
// The conventions are those of docs/CONVENTIONS.md and ADR 0038: right-handed, Z up, angles in radians, and
// the Euler angles turned in the order Rz × Ry × Rx. Points and directions are columns, so a matrix product
// applies the right-hand matrix first: the model matrix of a bone is parent × local, and a local matrix is T
// × R.
//
// GLM is configured by Engine/Core/CMakeLists.txt, the same way for every file that sees this header:
// - GLM_FORCE_EXPLICIT_CTOR: a double becomes a float, and a float a double, only where the code says so;
// - GLM_FORCE_CTOR_INIT: a vector made without values is zero, and a quaternion or a matrix is the identity;
// - GLM_FORCE_XYZW_ONLY: the components are only x, y, z and w, as plain members;
// - GLM_FORCE_QUAT_DATA_XYZW: a quaternion is written x, y, z, w in the code, as it is kept in memory, in the
//   model of the cache and in glTF.

#if !defined(GLM_FORCE_EXPLICIT_CTOR) || !defined(GLM_FORCE_CTOR_INIT) || !defined(GLM_FORCE_XYZW_ONLY) ||   \
    !defined(GLM_FORCE_QUAT_DATA_XYZW)
#error "The options of GLM come from Engine/Core/CMakeLists.txt: link Nexum::Core to include this header."
#endif

#include <cmath>

#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace nexum::core {

// The types stored by the engine, in float.
using Vec2 = glm::vec2;
using Vec3 = glm::vec3;
using Quat = glm::quat;
using Mat4 = glm::mat4;

// The types of the calculations that are rounded to float only at the end, such as the conversion of a model.
using DVec3 = glm::dvec3;
using DQuat = glm::dquat;
using DMat4 = glm::dmat4;

template <typename T>
[[nodiscard]] T Dot(const glm::vec<3, T>& left, const glm::vec<3, T>& right) noexcept {
    return glm::dot(left, right);
}

// Right-handed: Cross(X, Y) is Z.
template <typename T>
[[nodiscard]] glm::vec<3, T> Cross(const glm::vec<3, T>& left, const glm::vec<3, T>& right) noexcept {
    return glm::cross(left, right);
}

template <typename T>
[[nodiscard]] T Length(const glm::vec<3, T>& vector) noexcept {
    return glm::length(vector);
}

// The vector with length 1. A zero vector has no direction: the caller checks the length first.
template <typename T>
[[nodiscard]] glm::vec<3, T> Normalize(const glm::vec<3, T>& vector) noexcept {
    return glm::normalize(vector);
}

// The angle between two directions, in radians, from 0 to pi. Neither needs length 1. It uses the arc tangent
// of the sine and the cosine, which stays precise for small angles, where the arc cosine of the dot product
// does not. With a zero vector, the angle is 0.
template <typename T>
[[nodiscard]] T AngleBetween(const glm::vec<3, T>& left, const glm::vec<3, T>& right) noexcept {
    return std::atan2(Length(Cross(left, right)), Dot(left, right));
}

// The rotation of the Euler angles (x, y, z), in radians: first around X, then Y, then Z, so R = Rz × Ry × Rx
// (ADR 0038).
template <typename T>
[[nodiscard]] glm::qua<T> RotationFromEuler(const glm::vec<3, T>& radians) noexcept {
    const glm::vec<3, T> axisX{T{1}, T{0}, T{0}};
    const glm::vec<3, T> axisY{T{0}, T{1}, T{0}};
    const glm::vec<3, T> axisZ{T{0}, T{0}, T{1}};
    return glm::angleAxis(radians.z, axisZ) * glm::angleAxis(radians.y, axisY) *
           glm::angleAxis(radians.x, axisX);
}

// The matrix that turns and then moves: T × R.
template <typename T>
[[nodiscard]] glm::mat<4, 4, T> MakeTransform(const glm::vec<3, T>& translation,
                                              const glm::qua<T>& rotation) noexcept {
    return glm::translate(glm::mat<4, 4, T>{T{1}}, translation) * glm::mat4_cast(rotation);
}

// The point after the matrix, with the translation.
template <typename T>
[[nodiscard]] glm::vec<3, T> TransformPoint(const glm::mat<4, 4, T>& matrix,
                                            const glm::vec<3, T>& point) noexcept {
    return glm::vec<3, T>{matrix * glm::vec<4, T>{point, T{1}}};
}

// The direction after the matrix, without the translation.
template <typename T>
[[nodiscard]] glm::vec<3, T> TransformDirection(const glm::mat<4, 4, T>& matrix,
                                                const glm::vec<3, T>& direction) noexcept {
    return glm::vec<3, T>{matrix * glm::vec<4, T>{direction, T{0}}};
}

// The matrix that undoes this one. A matrix without an inverse (determinant 0) gives values that are not
// finite.
template <typename T>
[[nodiscard]] glm::mat<4, 4, T> Inverse(const glm::mat<4, 4, T>& matrix) noexcept {
    return glm::inverse(matrix);
}

// The rotation that undoes this one.
template <typename T>
[[nodiscard]] glm::qua<T> Inverse(const glm::qua<T>& rotation) noexcept {
    return glm::inverse(rotation);
}

} // namespace nexum::core
