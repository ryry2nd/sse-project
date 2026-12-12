#pragma once

#include <cstdint>
#include <limits>
#include <boost/multiprecision/cpp_bin_float.hpp>

using namespace boost::multiprecision;

template<std::size_t DecimalTarget=5>
struct SuperFloat {
	using BigFloat = number<cpp_bin_float<256>>;

	inline static const BigFloat max_value =
		(BigFloat(2) -
		ldexp(
			BigFloat(1), -static_cast<int>(DecimalTarget)))
		*
		ldexp(
			BigFloat(1),
			static_cast<int>(std::numeric_limits<BigFloat>::max_exponent - 1)
		);
	union {
        double inline_data;
        void* heap_data;
    };
    uintptr_t metadata;
};