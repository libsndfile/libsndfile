/*
** Copyright (C) 2006-2012 Erik de Castro Lopo <erikd@mega-nerd.com>
**
** This program is free software; you can redistribute it and/or modify
** it under the terms of the GNU Lesser General Public License as published by
** the Free Software Foundation; either version 2.1 of the License, or
** (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU Lesser General Public License for more details.
**
** You should have received a copy of the GNU Lesser General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
*/

/* - M_PI in <math.h>
 */
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 700
#endif

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <math.h>

#include "common.h"
#include "test_main.h"

void
test_float_convert (void)
{	static float data [] =
	{	0.0, 1.0, -1.0, 1.0 * M_PI, -1.0 * M_PI,
		1e9, -1e9, 1e-9, -1e-9, 1e-10, -1e-10,
		1e-19, -1e-19, 1e19, -1e19, 1e-20, -1e-20,
		} ;

	int k ;

	print_test_name (__func__) ;

	for (k = 0 ; k < ARRAY_LEN (data) ; k++)
	{	unsigned char bytes [4] ;
		float test ;

		float32_le_write (data [k], bytes) ;
		test = float32_le_read (bytes) ;

		if (fabs (data [k] - test) > 1e-20)
		{	printf ("\n\nLine %d : Test %d, little endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k], test) ;
			exit (1) ;
			} ;

		float32_be_write (data [k], bytes) ;
		test = float32_be_read (bytes) ;

		if (fabs (data [k] - test) > 1e-20)
		{	printf ("\n\nLine %d : Test %d, big endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k], test) ;
			exit (1) ;
			} ;

		} ;

	puts ("ok") ;
} /* test_float_convert */

static int
nonfinite_equal (float a, float b)
{	if (signbit (a) != signbit (b))
		return 0 ;

	if (isnan (a) || isnan (b))
		return isnan (a) && isnan (b) ;

	return a == b ;
} /* nonfinite_equal */

void
test_float_nonfinite (void)
{	const struct
	{	float value ;
		unsigned char le [4] ;
		unsigned char be [4] ;
	} data [] =
	{	{	INFINITY,			{ 0x00, 0x00, 0x80, 0x7F },	{ 0x7F, 0x80, 0x00, 0x00 } },
		{	-INFINITY,			{ 0x00, 0x00, 0x80, 0xFF },	{ 0xFF, 0x80, 0x00, 0x00 } },
		{	copysignf (NAN, 1.0f),		{ 0x00, 0x00, 0xC0, 0x7F },	{ 0x7F, 0xC0, 0x00, 0x00 } },
		{	copysignf (NAN, -1.0f),		{ 0x00, 0x00, 0xC0, 0xFF },	{ 0xFF, 0xC0, 0x00, 0x00 } },
		} ;

	int k ;

	print_test_name (__func__) ;

	for (k = 0 ; k < ARRAY_LEN (data) ; k++)
	{	unsigned char bytes [4] ;
		float test ;

		float32_le_write (data [k].value, bytes) ;

		if (memcmp (bytes, data [k].le, sizeof (bytes)) != 0)
		{	printf ("\n\nLine %d : Test %d, little endian bytes %02X %02X %02X %02X, expected %02X %02X %02X %02X.\n\n", __LINE__, k,
				bytes [0], bytes [1], bytes [2], bytes [3],
				data [k].le [0], data [k].le [1], data [k].le [2], data [k].le [3]) ;
			exit (1) ;
			} ;

		test = float32_le_read (bytes) ;

		if (! nonfinite_equal (test, data [k].value))
		{	printf ("\n\nLine %d : Test %d, little endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k].value, test) ;
			exit (1) ;
			} ;

		float32_be_write (data [k].value, bytes) ;

		if (memcmp (bytes, data [k].be, sizeof (bytes)) != 0)
		{	printf ("\n\nLine %d : Test %d, big endian bytes %02X %02X %02X %02X, expected %02X %02X %02X %02X.\n\n", __LINE__, k,
				bytes [0], bytes [1], bytes [2], bytes [3],
				data [k].be [0], data [k].be [1], data [k].be [2], data [k].be [3]) ;
			exit (1) ;
			} ;

		test = float32_be_read (bytes) ;

		if (! nonfinite_equal (test, data [k].value))
		{	printf ("\n\nLine %d : Test %d, big endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k].value, test) ;
			exit (1) ;
			} ;

		} ;

	puts ("ok") ;
} /* test_float_nonfinite */

void
test_double_convert (void)
{	static double data [] =
	{	0.0, 1.0, -1.0, 1.0 * M_PI, -1.0 * M_PI,
		1e9, -1e9, 1e-9, -1e-9, 1e-10, -1e-10,
		1e-19, -1e-19, 1e19, -1e19, 1e-20, -1e-20,
		} ;

	int k ;

	print_test_name (__func__) ;

	for (k = 0 ; k < ARRAY_LEN (data) ; k++)
	{	unsigned char bytes [8] ;
		double test ;

		double64_le_write (data [k], bytes) ;
		test = double64_le_read (bytes) ;

		if (fabs (data [k] - test) > 1e-20)
		{	printf ("\n\nLine %d : Test %d, little endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k], test) ;
			exit (1) ;
			} ;

		double64_be_write (data [k], bytes) ;
		test = double64_be_read (bytes) ;

		if (fabs (data [k] - test) > 1e-20)
		{	printf ("\n\nLine %d : Test %d, big endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k], test) ;
			exit (1) ;
			} ;

		} ;

	puts ("ok") ;
} /* test_double_convert */

static int
double_nonfinite_equal (double a, double b)
{	if (signbit (a) != signbit (b))
		return 0 ;

	if (isnan (a) || isnan (b))
		return isnan (a) && isnan (b) ;

	return a == b ;
} /* double_nonfinite_equal */

void
test_double_nonfinite (void)
{	const struct
	{	double value ;
		unsigned char le [8] ;
		unsigned char be [8] ;
	} data [] =
	{	{	INFINITY,			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0x7F },	{ 0x7F, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
		{	-INFINITY,			{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF0, 0xFF },	{ 0xFF, 0xF0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
		{	copysign (NAN, 1.0),	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0x7F },	{ 0x7F, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
		{	copysign (NAN, -1.0),	{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xF8, 0xFF },	{ 0xFF, 0xF8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 } },
		} ;

	int k ;

	print_test_name (__func__) ;

	for (k = 0 ; k < ARRAY_LEN (data) ; k++)
	{	unsigned char bytes [8] ;
		double test ;

		double64_le_write (data [k].value, bytes) ;

		if (memcmp (bytes, data [k].le, sizeof (bytes)) != 0)
		{	printf ("\n\nLine %d : Test %d, little endian bytes mismatch.\n\n", __LINE__, k) ;
			exit (1) ;
			} ;

		test = double64_le_read (bytes) ;

		if (! double_nonfinite_equal (test, data [k].value))
		{	printf ("\n\nLine %d : Test %d, little endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k].value, test) ;
			exit (1) ;
			} ;

		double64_be_write (data [k].value, bytes) ;

		if (memcmp (bytes, data [k].be, sizeof (bytes)) != 0)
		{	printf ("\n\nLine %d : Test %d, big endian bytes mismatch.\n\n", __LINE__, k) ;
			exit (1) ;
			} ;

		test = double64_be_read (bytes) ;

		if (! double_nonfinite_equal (test, data [k].value))
		{	printf ("\n\nLine %d : Test %d, big endian error %.15g -> %.15g.\n\n", __LINE__, k, data [k].value, test) ;
			exit (1) ;
			} ;

		} ;

	puts ("ok") ;
} /* test_double_nonfinite */

