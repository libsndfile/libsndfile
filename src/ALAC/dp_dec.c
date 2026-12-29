/*
 * Copyright (c) 2011 Apple Inc. All rights reserved.
 *
 * @APPLE_APACHE_LICENSE_HEADER_START@
 *
 * Licensed under the Apache License, Version 2.0 (the "License") ;
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *	 http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * @APPLE_APACHE_LICENSE_HEADER_END@
 */

/*
	File:		dp_dec.c

	Contains:	Dynamic Predictor decode routines

	Copyright:	(c) 2001-2011 Apple, Inc.
*/


#include <string.h>

#include "dplib.h"
#include "shift.h"

#if __GNUC__
#define ALWAYS_INLINE		__attribute__ ((always_inline))
#elif defined _MSC_VER
#define ALWAYS_INLINE		__forceinline
#else
#define ALWAYS_INLINE
#endif

#define LOOP_ALIGN

static inline int32_t ALWAYS_INLINE
sign_of_int (int32_t i)
{
	int32_t negishift ;

	negishift = (0u - (uint32_t) i) >> 31 ;
	return negishift | (i >> 31) ;
}

/* del0 -= weight * ((sgn * x) >> denshift), with the product, the scaled
** term and the update all wrapping in 32 bits. */

static inline int32_t ALWAYS_INLINE
adapt_del (int32_t del0, int32_t sgn, int32_t x, int32_t weight, uint32_t denshift)
{	int32_t		term ;

	term = (int32_t) ((uint32_t) sgn * (uint32_t) x) >> denshift ;
	return (int32_t) ((uint32_t) del0 - (uint32_t) weight * (uint32_t) term) ;
} /* adapt_del */

/*
** Apple's reference does the predictor arithmetic in int32_t and relies on
** 32-bit wraparound, which is undefined for signed types. Do it modulo 2^32
** in uint32_t and convert back, the way FFmpeg's lpc_prediction() does, so
** that the decoded output is unchanged.
*/

void
unpc_block (const int32_t * pc1, int32_t * out, int32_t num, int16_t * coefs, int32_t numactive, uint32_t chanbits, uint32_t denshift)
{
	register int16_t	a0, a1, a2, a3 ;
	register int32_t	b0, b1, b2, b3 ;
	int32_t					j, k, lim ;
	int32_t				sum1, sg, sgn, top, dd ;
	int32_t *			pout ;
	int32_t				del, del0 ;
	uint32_t			chanshift = 32 - chanbits ;
	int32_t				denhalf = denshift ? 1 << (denshift - 1) : 0 ;

	out [0] = pc1 [0] ;
	if (numactive == 0)
	{
		// just copy if numactive == 0 (but don't bother if in/out pointers the same)
		if ((num > 1) && (pc1 != out))
			memcpy (&out [1], &pc1 [1], (num - 1) * sizeof (int32_t)) ;
		return ;
	}
	if (numactive == 31)
	{
		// short-circuit if numactive == 31
		int32_t		prev ;

		/*	this code is written such that the in/out buffers can be the same
			to conserve buffer space on embedded devices like the iPod

			(original code)
			for (j = 1 ; j < num ; j++)
				del = pc1 [j] + out [j-1] ;
				out [j] = (del << chanshift) >> chanshift ;
		*/
		prev = out [0] ;
		for (j = 1 ; j < num ; j++)
		{
			del = (int32_t) ((uint32_t) pc1 [j] + (uint32_t) prev) ;
			prev = arith_shift_left (del, chanshift) >> chanshift ;
			out [j] = prev ;
		}
		return ;
	}

	for (j = 1 ; j <= numactive ; j++)
	{
		del = (int32_t) ((uint32_t) pc1 [j] + (uint32_t) out [j-1]) ;
		out [j] = arith_shift_left (del, chanshift) >> chanshift ;
	}

	lim = numactive + 1 ;

	if (numactive == 4)
	{
		// optimization for numactive == 4
		register int16_t	ia0, ia1, ia2, ia3 ;
		register int32_t	ib0, ib1, ib2, ib3 ;

		ia0 = coefs [0] ;
		ia1 = coefs [1] ;
		ia2 = coefs [2] ;
		ia3 = coefs [3] ;

		for (j = lim ; j < num ; j++)
		{
			LOOP_ALIGN

			top = out [j - lim] ;
			pout = out + j - 1 ;

			ib0 = (int32_t) ((uint32_t) top - (uint32_t) pout [0]) ;
			ib1 = (int32_t) ((uint32_t) top - (uint32_t) pout [-1]) ;
			ib2 = (int32_t) ((uint32_t) top - (uint32_t) pout [-2]) ;
			ib3 = (int32_t) ((uint32_t) top - (uint32_t) pout [-3]) ;

			sum1 = (int32_t) ((uint32_t) denhalf - (uint32_t) ia0 * ib0 - (uint32_t) ia1 * ib1
					- (uint32_t) ia2 * ib2 - (uint32_t) ia3 * ib3) >> denshift ;

			del = pc1 [j] ;
			del0 = del ;
			sg = sign_of_int (del) ;
			del = (int32_t) ((uint32_t) del + (uint32_t) top + (uint32_t) sum1) ;

			out [j] = arith_shift_left (del, chanshift) >> chanshift ;

			if (sg > 0)
			{
				sgn = sign_of_int (ib3) ;
				ia3 -= sgn ;
				del0 = adapt_del (del0, sgn, ib3, 4 - 3, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (ib2) ;
				ia2 -= sgn ;
				del0 = adapt_del (del0, sgn, ib2, 4 - 2, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (ib1) ;
				ia1 -= sgn ;
				del0 = adapt_del (del0, sgn, ib1, 4 - 1, denshift) ;
				if (del0 <= 0)
					continue ;

				ia0 -= sign_of_int (ib0) ;
			}
			else if (sg < 0)
			{
				// note: to avoid unnecessary negations, we flip the value of "sgn"
				sgn = -sign_of_int (ib3) ;
				ia3 -= sgn ;
				del0 = adapt_del (del0, sgn, ib3, 4 - 3, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (ib2) ;
				ia2 -= sgn ;
				del0 = adapt_del (del0, sgn, ib2, 4 - 2, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (ib1) ;
				ia1 -= sgn ;
				del0 = adapt_del (del0, sgn, ib1, 4 - 1, denshift) ;
				if (del0 >= 0)
					continue ;

				ia0 += sign_of_int (ib0) ;
			}
		}

		coefs [0] = ia0 ;
		coefs [1] = ia1 ;
		coefs [2] = ia2 ;
		coefs [3] = ia3 ;
	}
	else if (numactive == 8)
	{
		register int16_t	a4, a5, a6, a7 ;
		register int32_t	b4, b5, b6, b7 ;

		// optimization for numactive == 8
		a0 = coefs [0] ;
		a1 = coefs [1] ;
		a2 = coefs [2] ;
		a3 = coefs [3] ;
		a4 = coefs [4] ;
		a5 = coefs [5] ;
		a6 = coefs [6] ;
		a7 = coefs [7] ;

		for (j = lim ; j < num ; j++)
		{
			LOOP_ALIGN

			top = out [j - lim] ;
			pout = out + j - 1 ;

			b0 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b1 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b2 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b3 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b4 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b5 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b6 = (int32_t) ((uint32_t) top - (uint32_t) (*pout--)) ;
			b7 = (int32_t) ((uint32_t) top - (uint32_t) (*pout)) ;
			pout += 8 ;

			sum1 = (int32_t) ((uint32_t) denhalf - (uint32_t) a0 * b0 - (uint32_t) a1 * b1
					- (uint32_t) a2 * b2 - (uint32_t) a3 * b3 - (uint32_t) a4 * b4
					- (uint32_t) a5 * b5 - (uint32_t) a6 * b6 - (uint32_t) a7 * b7) >> denshift ;

			del = pc1 [j] ;
			del0 = del ;
			sg = sign_of_int (del) ;
			del = (int32_t) ((uint32_t) del + (uint32_t) top + (uint32_t) sum1) ;

			out [j] = arith_shift_left (del, chanshift) >> chanshift ;

			if (sg > 0)
			{
				sgn = sign_of_int (b7) ;
				a7 -= sgn ;
				del0 = adapt_del (del0, sgn, b7, 1, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b6) ;
				a6 -= sgn ;
				del0 = adapt_del (del0, sgn, b6, 2, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b5) ;
				a5 -= sgn ;
				del0 = adapt_del (del0, sgn, b5, 3, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b4) ;
				a4 -= sgn ;
				del0 = adapt_del (del0, sgn, b4, 4, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b3) ;
				a3 -= sgn ;
				del0 = adapt_del (del0, sgn, b3, 5, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b2) ;
				a2 -= sgn ;
				del0 = adapt_del (del0, sgn, b2, 6, denshift) ;
				if (del0 <= 0)
					continue ;

				sgn = sign_of_int (b1) ;
				a1 -= sgn ;
				del0 = adapt_del (del0, sgn, b1, 7, denshift) ;
				if (del0 <= 0)
					continue ;

				a0 -= sign_of_int (b0) ;
			}
			else if (sg < 0)
			{
				// note: to avoid unnecessary negations, we flip the value of "sgn"
				sgn = -sign_of_int (b7) ;
				a7 -= sgn ;
				del0 = adapt_del (del0, sgn, b7, 1, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b6) ;
				a6 -= sgn ;
				del0 = adapt_del (del0, sgn, b6, 2, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b5) ;
				a5 -= sgn ;
				del0 = adapt_del (del0, sgn, b5, 3, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b4) ;
				a4 -= sgn ;
				del0 = adapt_del (del0, sgn, b4, 4, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b3) ;
				a3 -= sgn ;
				del0 = adapt_del (del0, sgn, b3, 5, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b2) ;
				a2 -= sgn ;
				del0 = adapt_del (del0, sgn, b2, 6, denshift) ;
				if (del0 >= 0)
					continue ;

				sgn = -sign_of_int (b1) ;
				a1 -= sgn ;
				del0 = adapt_del (del0, sgn, b1, 7, denshift) ;
				if (del0 >= 0)
					continue ;

				a0 += sign_of_int (b0) ;
			}
		}

		coefs [0] = a0 ;
		coefs [1] = a1 ;
		coefs [2] = a2 ;
		coefs [3] = a3 ;
		coefs [4] = a4 ;
		coefs [5] = a5 ;
		coefs [6] = a6 ;
		coefs [7] = a7 ;
	}
	else
	{
		// general case
		for (j = lim ; j < num ; j++)
		{
			LOOP_ALIGN

			sum1 = 0 ;
			pout = out + j - 1 ;
			top = out [j-lim] ;

			for (k = 0 ; k < numactive ; k++)
				sum1 = (int32_t) ((uint32_t) sum1 + (uint32_t) coefs [k] * ((uint32_t) pout [-k] - (uint32_t) top)) ;

			del = pc1 [j] ;
			del0 = del ;
			sg = sign_of_int (del) ;
			sum1 = (int32_t) ((uint32_t) sum1 + (uint32_t) denhalf) >> denshift ;
			del = (int32_t) ((uint32_t) del + (uint32_t) top + (uint32_t) sum1) ;
			out [j] = arith_shift_left (del, chanshift) >> chanshift ;

			if (sg > 0)
			{
				for (k = (numactive - 1) ; k >= 0 ; k--)
				{
					dd = (int32_t) ((uint32_t) top - (uint32_t) pout [-k]) ;
					sgn = sign_of_int (dd) ;
					coefs [k] -= sgn ;
					del0 = adapt_del (del0, sgn, dd, numactive - k, denshift) ;
					if (del0 <= 0)
						break ;
				}
			}
			else if (sg < 0)
			{
				for (k = (numactive - 1) ; k >= 0 ; k--)
				{
					dd = (int32_t) ((uint32_t) top - (uint32_t) pout [-k]) ;
					sgn = sign_of_int (dd) ;
					coefs [k] += sgn ;
					del0 = adapt_del (del0, -sgn, dd, numactive - k, denshift) ;
					if (del0 >= 0)
						break ;
				}
			}
		}
	}
}
