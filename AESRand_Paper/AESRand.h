#ifndef AESRAND_H
#define AESRAND_H

// I expect ifdefs galore in this file 

#if __amd64__
#include <immintrin.h>
typedef __m128i simd128;
typedef __m128 simd128_float;
typedef __m128i simd128_uint32;
#endif

#if _ARCH_PPC64
#include <altivec.h>
typedef vector unsigned long long  simd128;
typedef vector float simd128_float;
typedef vector unsigned int simd128_uint32;
#endif

#if __aarch64__ 
#include <arm_neon.h>
typedef uint8x16_t  simd128;
typedef float32x4_t simd128_float;
typedef uint32x4_t simd128_uint32;
#endif

#include <array>
#include <cstddef>
#include <cstdint>

#if defined(__amd64__)

static inline simd128 AESRand_increment_vec() {
	return _mm_set_epi8(0x2f, 0x2b, 0x29, 0x25, 0x1f, 0x1d, 0x17, 0x13,
			0x11, 0x0D, 0x0B, 0x07, 0x05, 0x03, 0x02, 0x01);
}

inline simd128 AESRand_init() {
	return _mm_setzero_si128();
}

inline void AESRand_increment(simd128& state) {
	state = _mm_add_epi64(state, AESRand_increment_vec());
}

inline void AESRand_jump(simd128& state, uint64_t steps) {
	constexpr uint64_t kIncLo = 0x110d0b0705030201ULL;
	constexpr uint64_t kIncHi = 0x2f2b29251f1d1713ULL;
	const simd128 delta = _mm_set_epi64x(
		static_cast<long long>(kIncHi * steps),
		static_cast<long long>(kIncLo * steps));
	state = _mm_add_epi64(state, delta);
}

inline std::array<simd128, 2> AESRand_rand(const simd128 state) {
	const simd128 inc = AESRand_increment_vec();
	const simd128 penultimate = _mm_aesenc_si128(state, inc);
	return {_mm_aesenc_si128(penultimate, inc), _mm_aesdec_si128(penultimate, inc)};
}

static inline __m128 AESRand_toFloats(__m128i input) {
	const __m128i isolate = _mm_and_si128(input, _mm_set1_epi32(0x007fffff));
	const __m128i addExponent = _mm_or_si128(_mm_set1_epi32(0x3f800000), isolate);
	return _mm_sub_ps(_mm_castsi128_ps(addExponent), _mm_set1_ps(1.0f));
}

inline std::array<uint32_t, 8> AESRand_rand_uint32(const simd128 state) {
	auto rands = AESRand_rand(state);
	std::array<uint32_t, 8> toReturn;
	_mm_storeu_si128(reinterpret_cast<__m128i*>(&toReturn[0]), rands[0]);
	_mm_storeu_si128(reinterpret_cast<__m128i*>(&toReturn[4]), rands[1]);
	return toReturn;
}

inline std::array<float, 8> AESRand_rand_float(const simd128 state) {
	auto rands = AESRand_rand(state);
	const __m128 simd0 = AESRand_toFloats(rands[0]);
	const __m128 simd1 = AESRand_toFloats(rands[1]);
	std::array<float, 8> toReturn;
	_mm_storeu_ps(&toReturn[0], simd0);
	_mm_storeu_ps(&toReturn[4], simd1);
	return toReturn;
}

inline void AESRand_fill_uint32(simd128& state, uint32_t* out, size_t count) {
	const simd128 inc = AESRand_increment_vec();
	size_t i = 0;

#if defined(__VAES__) && defined(__AVX2__)
	if (count >= 32) {
		const __m256i inc256 = _mm256_broadcastsi128_si256(inc);
		const __m256i inc4 = _mm256_slli_epi64(inc256, 2);
		const simd128 s1 = _mm_add_epi64(state, inc);
		const simd128 s2 = _mm_add_epi64(s1, inc);
		const simd128 s3 = _mm_add_epi64(s2, inc);
		const simd128 s4 = _mm_add_epi64(s3, inc);
		__m256i st01 = _mm256_set_m128i(s2, s1);
		__m256i st23 = _mm256_set_m128i(s4, s3);

		for (; i + 32 <= count; i += 32) {
			const __m256i p01 = _mm256_aesenc_epi128(st01, inc256);
			const __m256i p23 = _mm256_aesenc_epi128(st23, inc256);
			const __m256i e01 = _mm256_aesenc_epi128(p01, inc256);
			const __m256i d01 = _mm256_aesdec_epi128(p01, inc256);
			const __m256i e23 = _mm256_aesenc_epi128(p23, inc256);
			const __m256i d23 = _mm256_aesdec_epi128(p23, inc256);
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i),      _mm256_permute2x128_si256(e01, d01, 0x20));
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i + 8),  _mm256_permute2x128_si256(e01, d01, 0x31));
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i + 16), _mm256_permute2x128_si256(e23, d23, 0x20));
			_mm256_storeu_si256(reinterpret_cast<__m256i*>(out + i + 24), _mm256_permute2x128_si256(e23, d23, 0x31));
			st01 = _mm256_add_epi64(st01, inc4);
			st23 = _mm256_add_epi64(st23, inc4);
		}
		state = _mm_sub_epi64(_mm256_castsi256_si128(st01), inc);
	}
#else
	if (count >= 32) {
		const simd128 inc4 = _mm_slli_epi64(inc, 2);
		simd128 s0 = _mm_add_epi64(state, inc);
		simd128 s1 = _mm_add_epi64(s0, inc);
		simd128 s2 = _mm_add_epi64(s1, inc);
		simd128 s3 = _mm_add_epi64(s2, inc);

		for (; i + 32 <= count; i += 32) {
			const simd128 p0 = _mm_aesenc_si128(s0, inc);
			const simd128 p1 = _mm_aesenc_si128(s1, inc);
			const simd128 p2 = _mm_aesenc_si128(s2, inc);
			const simd128 p3 = _mm_aesenc_si128(s3, inc);
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i),      _mm_aesenc_si128(p0, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 4),  _mm_aesdec_si128(p0, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 8),  _mm_aesenc_si128(p1, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 12), _mm_aesdec_si128(p1, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 16), _mm_aesenc_si128(p2, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 20), _mm_aesdec_si128(p2, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 24), _mm_aesenc_si128(p3, inc));
			_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 28), _mm_aesdec_si128(p3, inc));
			s0 = _mm_add_epi64(s0, inc4);
			s1 = _mm_add_epi64(s1, inc4);
			s2 = _mm_add_epi64(s2, inc4);
			s3 = _mm_add_epi64(s3, inc4);
		}
		state = _mm_sub_epi64(s0, inc);
	}
#endif

	for (; i + 8 <= count; i += 8) {
		state = _mm_add_epi64(state, inc);
		const simd128 p = _mm_aesenc_si128(state, inc);
		_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i),     _mm_aesenc_si128(p, inc));
		_mm_storeu_si128(reinterpret_cast<__m128i*>(out + i + 4), _mm_aesdec_si128(p, inc));
	}
	if (i < count) {
		state = _mm_add_epi64(state, inc);
		auto tail = AESRand_rand_uint32(state);
		for (size_t k = 0; i + k < count; ++k) {
			out[i + k] = tail[k];
		}
	}
}

inline void AESRand_fill_float(simd128& state, float* out, size_t count) {
	const simd128 inc = AESRand_increment_vec();
	size_t i = 0;

#if defined(__VAES__) && defined(__AVX2__)
	if (count >= 32) {
		const __m256i inc256 = _mm256_broadcastsi128_si256(inc);
		const __m256i inc4 = _mm256_slli_epi64(inc256, 2);
		const __m256i mask = _mm256_set1_epi32(0x007fffff);
		const __m256i exp1 = _mm256_set1_epi32(0x3f800000);
		const __m256 one = _mm256_set1_ps(1.0f);

		const simd128 s1 = _mm_add_epi64(state, inc);
		const simd128 s2 = _mm_add_epi64(s1, inc);
		const simd128 s3 = _mm_add_epi64(s2, inc);
		const simd128 s4 = _mm_add_epi64(s3, inc);
		__m256i st01 = _mm256_set_m128i(s2, s1);
		__m256i st23 = _mm256_set_m128i(s4, s3);

		auto toFloats256 = [&](__m256i v) -> __m256 {
			return _mm256_sub_ps(_mm256_castsi256_ps(_mm256_or_si256(_mm256_and_si256(v, mask), exp1)), one);
		};

		for (; i + 32 <= count; i += 32) {
			const __m256i p01 = _mm256_aesenc_epi128(st01, inc256);
			const __m256i p23 = _mm256_aesenc_epi128(st23, inc256);
			const __m256i e01 = _mm256_aesenc_epi128(p01, inc256);
			const __m256i d01 = _mm256_aesdec_epi128(p01, inc256);
			const __m256i e23 = _mm256_aesenc_epi128(p23, inc256);
			const __m256i d23 = _mm256_aesdec_epi128(p23, inc256);
			_mm256_storeu_ps(out + i,      toFloats256(_mm256_permute2x128_si256(e01, d01, 0x20)));
			_mm256_storeu_ps(out + i + 8,  toFloats256(_mm256_permute2x128_si256(e01, d01, 0x31)));
			_mm256_storeu_ps(out + i + 16, toFloats256(_mm256_permute2x128_si256(e23, d23, 0x20)));
			_mm256_storeu_ps(out + i + 24, toFloats256(_mm256_permute2x128_si256(e23, d23, 0x31)));
			st01 = _mm256_add_epi64(st01, inc4);
			st23 = _mm256_add_epi64(st23, inc4);
		}
		state = _mm_sub_epi64(_mm256_castsi256_si128(st01), inc);
	}
#else
	if (count >= 32) {
		const simd128 inc4 = _mm_slli_epi64(inc, 2);
		simd128 s0 = _mm_add_epi64(state, inc);
		simd128 s1 = _mm_add_epi64(s0, inc);
		simd128 s2 = _mm_add_epi64(s1, inc);
		simd128 s3 = _mm_add_epi64(s2, inc);

		for (; i + 32 <= count; i += 32) {
			const simd128 p0 = _mm_aesenc_si128(s0, inc);
			const simd128 p1 = _mm_aesenc_si128(s1, inc);
			const simd128 p2 = _mm_aesenc_si128(s2, inc);
			const simd128 p3 = _mm_aesenc_si128(s3, inc);
			_mm_storeu_ps(out + i,      AESRand_toFloats(_mm_aesenc_si128(p0, inc)));
			_mm_storeu_ps(out + i + 4,  AESRand_toFloats(_mm_aesdec_si128(p0, inc)));
			_mm_storeu_ps(out + i + 8,  AESRand_toFloats(_mm_aesenc_si128(p1, inc)));
			_mm_storeu_ps(out + i + 12, AESRand_toFloats(_mm_aesdec_si128(p1, inc)));
			_mm_storeu_ps(out + i + 16, AESRand_toFloats(_mm_aesenc_si128(p2, inc)));
			_mm_storeu_ps(out + i + 20, AESRand_toFloats(_mm_aesdec_si128(p2, inc)));
			_mm_storeu_ps(out + i + 24, AESRand_toFloats(_mm_aesenc_si128(p3, inc)));
			_mm_storeu_ps(out + i + 28, AESRand_toFloats(_mm_aesdec_si128(p3, inc)));
			s0 = _mm_add_epi64(s0, inc4);
			s1 = _mm_add_epi64(s1, inc4);
			s2 = _mm_add_epi64(s2, inc4);
			s3 = _mm_add_epi64(s3, inc4);
		}
		state = _mm_sub_epi64(s0, inc);
	}
#endif

	for (; i + 8 <= count; i += 8) {
		state = _mm_add_epi64(state, inc);
		const simd128 p = _mm_aesenc_si128(state, inc);
		_mm_storeu_ps(out + i,     AESRand_toFloats(_mm_aesenc_si128(p, inc)));
		_mm_storeu_ps(out + i + 4, AESRand_toFloats(_mm_aesdec_si128(p, inc)));
	}
	if (i < count) {
		state = _mm_add_epi64(state, inc);
		auto tail = AESRand_rand_float(state);
		for (size_t k = 0; i + k < count; ++k) {
			out[i + k] = tail[k];
		}
	}
}

#else

simd128 AESRand_init();
void AESRand_increment(simd128& state);
std::array<simd128, 2> AESRand_rand(const simd128 state);

std::array<float, 8> AESRand_rand_float(const simd128 state); 
std::array<uint32_t, 8> AESRand_rand_uint32(const simd128 state); 

#endif

/*
std::array<uint32_t, 8> AESRand_randInt_range16(const simd128 state, uint16_t lower_bound, uint16_t upper_bound); 
std::array<uint32_t, 4> AESRand_randInt_range32(const simd128 state, uint32_t lower_bound, uint32_t upper_bound); 
uint64_t AESRand_randInt_range64(const simd128 state, uint64_t lower_bound, uint64_t upper_bound); 
*/

#endif
