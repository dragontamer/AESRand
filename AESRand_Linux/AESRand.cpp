#include <iostream>
#include <immintrin.h>
#include <array>


__m128i AESRand_init(){
	return _mm_setzero_si128(); 
}

__m128i increment = _mm_set_epi8(0x2f, 0x2b, 0x29, 0x25, 0x1f, 0x1d, 0x17, 0x13, 
		0x11, 0x0D, 0x0B, 0x07, 0x05, 0x03, 0x02, 0x01); 

void AESRand_increment(__m128i& state){
	state += increment; 
}

std::array<__m128i, 2> AESRand_rand(const __m128i state){
	__m128i penultimate = _mm_aesenc_si128(state, increment); 
	return {_mm_aesenc_si128(penultimate, increment), _mm_aesdec_si128(penultimate, increment)};
}

int main(){
	std::cout << "Running 5-billion iterations (160 Billion-bytes of Random Data)" << std::endl; 
	constexpr long long kIterations = 5000000000LL;
	__m128i state = AESRand_init();
	__m128i total = _mm_setzero_si128();
	__m128i total2 = _mm_setzero_si128();

#if defined(__VAES__) && defined(__AVX2__)
	const __m256i inc256 = _mm256_broadcastsi128_si256(increment);
	const __m256i inc4 = _mm256_slli_epi64(inc256, 2);
	const __m128i s1 = _mm_add_epi64(state, increment);
	const __m128i s2 = _mm_add_epi64(s1, increment);
	const __m128i s3 = _mm_add_epi64(s2, increment);
	const __m128i s4 = _mm_add_epi64(s3, increment);
	__m256i st01 = _mm256_set_m128i(s2, s1);
	__m256i st23 = _mm256_set_m128i(s4, s3);
	__m256i acc0 = _mm256_setzero_si256();
	__m256i acc1 = _mm256_setzero_si256();
	__m256i acc2 = _mm256_setzero_si256();
	__m256i acc3 = _mm256_setzero_si256();

	for(long long i = 0; i < kIterations; i += 4){
		const __m256i p01 = _mm256_aesenc_epi128(st01, inc256);
		const __m256i p23 = _mm256_aesenc_epi128(st23, inc256);
		acc0 = _mm256_add_epi64(acc0, _mm256_aesenc_epi128(p01, inc256));
		acc1 = _mm256_add_epi64(acc1, _mm256_aesdec_epi128(p01, inc256));
		acc2 = _mm256_add_epi64(acc2, _mm256_aesenc_epi128(p23, inc256));
		acc3 = _mm256_add_epi64(acc3, _mm256_aesdec_epi128(p23, inc256));
		st01 = _mm256_add_epi64(st01, inc4);
		st23 = _mm256_add_epi64(st23, inc4);
	}
	const __m256i acc = _mm256_add_epi64(_mm256_add_epi64(acc0, acc1), _mm256_add_epi64(acc2, acc3));
	total = _mm_add_epi64(_mm256_castsi256_si128(acc), _mm256_extracti128_si256(acc, 1));
#else
	const __m128i inc4 = _mm_slli_epi64(increment, 2);
	__m128i s0 = _mm_add_epi64(state, increment);
	__m128i s1 = _mm_add_epi64(s0, increment);
	__m128i s2 = _mm_add_epi64(s1, increment);
	__m128i s3 = _mm_add_epi64(s2, increment);
	__m128i total3 = _mm_setzero_si128();
	__m128i total4 = _mm_setzero_si128();

	for(long long i = 0; i < kIterations; i += 4){
		const __m128i p0 = _mm_aesenc_si128(s0, increment);
		const __m128i p1 = _mm_aesenc_si128(s1, increment);
		const __m128i p2 = _mm_aesenc_si128(s2, increment);
		const __m128i p3 = _mm_aesenc_si128(s3, increment);
		total  = _mm_add_epi64(total,  _mm_aesenc_si128(p0, increment));
		total2 = _mm_add_epi64(total2, _mm_aesdec_si128(p0, increment));
		total3 = _mm_add_epi64(total3, _mm_aesenc_si128(p1, increment));
		total4 = _mm_add_epi64(total4, _mm_aesdec_si128(p1, increment));
		total  = _mm_add_epi64(total,  _mm_aesenc_si128(p2, increment));
		total2 = _mm_add_epi64(total2, _mm_aesdec_si128(p2, increment));
		total3 = _mm_add_epi64(total3, _mm_aesenc_si128(p3, increment));
		total4 = _mm_add_epi64(total4, _mm_aesdec_si128(p3, increment));
		s0 = _mm_add_epi64(s0, inc4);
		s1 = _mm_add_epi64(s1, inc4);
		s2 = _mm_add_epi64(s2, inc4);
		s3 = _mm_add_epi64(s3, inc4);
	}

	total = _mm_add_epi64(_mm_add_epi64(total, total2), _mm_add_epi64(total3, total4));
#endif
	std::cout << "Dummy print to negate optimizer: " << total[0] << std::endl;
}
