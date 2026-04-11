#ifndef TYPEMETA_H
#define TYPEMETA_H

#include <glaze/glaze.hpp>
#include <glm.hpp>
#include <gtc/quaternion.hpp>

template <>
struct glz::meta<glm::vec3> {
	using T = glm::vec3;
	static constexpr auto value = array(&T::x, &T::y, &T::z);
};

template <>
struct glz::meta<glm::vec4> {
	using T = glm::vec4;
	static constexpr auto value = array(&T::x, &T::y, &T::z, &T::w);
};

template <>
struct glz::meta<glm::quat> {
	using T = glm::quat;
	static constexpr auto value = array(&T::w, &T::x, &T::y, &T::z);
};

#endif // !TYPEMETA_H