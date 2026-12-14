#pragma once

#include <cassert>
#include <cmath>
#include <concepts>
#include <cstddef>

namespace olivia
{
	struct Vector2
	{
		static constexpr std::size_t size = 2;
		float x = 0, y = 0;

		constexpr float& operator[](std::size_t i)
		{
			assert(i < size);
			return i == 0 ? x : y;
		}

		constexpr const float& operator[](std::size_t i) const
		{
			assert(i < size);
			return i == 0 ? x : y;
		}

		constexpr bool operator==(const Vector2&) const = default;
	};

	struct Vector3
	{
		static constexpr std::size_t size = 3;
		float x = 0, y = 0, z = 0;

		constexpr float& operator[](std::size_t i)
		{
			assert(i < size);
			return i == 0 ? x : i == 1 ? y : z;
		}

		constexpr const float& operator[](std::size_t i) const
		{
			assert(i < size);
			return i == 0 ? x : i == 1 ? y : z;
		}

		constexpr bool operator==(const Vector3&) const = default;
	};

	struct Vector4
	{
		static constexpr std::size_t size = 4;
		float x = 0, y = 0, z = 0, w = 0;

		constexpr float& operator[](std::size_t i)
		{
			assert(i < size);
			return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
		}

		constexpr const float& operator[](std::size_t i) const
		{
			assert(i < size);
			return i == 0 ? x : i == 1 ? y : i == 2 ? z : w;
		}

		constexpr bool operator==(const Vector4&) const = default;
	};

	template <typename V>
	concept Vector = std::same_as<V, Vector2> || std::same_as<V, Vector3> || std::same_as<V, Vector4>;

	template <Vector V> constexpr V& operator+=(V& a, V b)
	{
		for (std::size_t i = 0; i < V::size; ++i)
			a[i] += b[i];
		return a;
	}

	template <Vector V> constexpr V operator+(V a, V b)
	{
		return a += b;
	}

	template <Vector V> constexpr V& operator-=(V& a, V b)
	{
		for (std::size_t i = 0; i < V::size; ++i)
			a[i] -= b[i];
		return a;
	}

	template <Vector V> constexpr V operator-(V a, V b)
	{
		return a -= b;
	}

	template <Vector V> constexpr V& operator*=(V& a, float b)
	{
		for (std::size_t i = 0; i < V::size; ++i)
			a[i] *= b;
		return a;
	}

	template <Vector V> constexpr V operator*(V a, float b)
	{
		return a *= b;
	}

	template <Vector V> constexpr V& operator/=(V& a, float b)
	{
		for (std::size_t i = 0; i < V::size; ++i)
			a[i] /= b;
		return a;
	}

	template <Vector V> constexpr V operator/(V a, float b)
	{
		return a /= b;
	}

	template <Vector V> constexpr V operator*(float scalar, V v)
	{
		return v * scalar;
	}

	template <Vector V> constexpr V operator-(V v)
	{
		return v * -1.0f;
	}

	template <Vector V> constexpr float dot(V a, V b)
	{
		float result = 0;
		for (std::size_t i = 0; i < V::size; ++i)
			result += a[i] * b[i];
		return result;
	}

	constexpr Vector3 cross(Vector3 a, Vector3 b)
	{
		return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
	}

	namespace detail
	{
		// double can represent the squared magnitude of any finite float vector.
		template <Vector V> inline double magnitude(V v)
		{
			double sum = 0;
			for (std::size_t i = 0; i < V::size; ++i)
			{
				const double component = v[i];
				sum += component * component;
			}
			return std::sqrt(sum);
		}
	}

	template <Vector V> inline float length(V v)
	{
		return static_cast<float>(detail::magnitude(v));
	}

	template <Vector V> inline V normalize(V v)
	{
		const double magnitude = detail::magnitude(v);
		if (magnitude == 0)
			return {};
		for (std::size_t i = 0; i < V::size; ++i)
			v[i] = static_cast<float>(v[i] / magnitude);
		return v;
	}

	template <Vector V> constexpr V lerp(V a, V b, float t)
	{
		for (std::size_t i = 0; i < V::size; ++i)
			a[i] = std::lerp(a[i], b[i], t);
		return a;
	}
} // namespace olivia
