/*
** Copyright (C) 2015-2016 Erik de Castro Lopo <erikd@mega-nerd.com>
**
** This program is free software; you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation; either version 2 of the License, or
** (at your option) any later version.
**
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
**
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software
** Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
*/

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <inttypes.h>

#if HAVE_UNISTD_H
#include <unistd.h>
#else
#include "sf_unistd.h"
#endif

#include <sndfile.h>

#include "dft_cmp.h"
#include "utils.h"

#define	BUFFER_LENGTH		10000
#define	SAMPLE_RATE			44010

static void	short_lrw_test	(const char *filename, int filetype, const short * output, int out_len) ;
static void	int_lrw_test	(const char *filename, int filetype, const int * output, int out_len) ;
static void	float_lrw_test	(const char *filename, int filetype, const float * output, int out_len) ;
static void	double_lrw_test	(const char *filename, int filetype, const double * output, int out_len) ;
static void	alac_noise_test	(int filetype, int bits) ;
static void	alac_ffmpeg_test (void) ;


static short	short_data [BUFFER_LENGTH] ;
static int		int_data [BUFFER_LENGTH] ;
static float	float_data [BUFFER_LENGTH] ;
static double	double_data [BUFFER_LENGTH] ;

int
main (int argc, char *argv [])
{	int do_all ;
	size_t k ;

	if (argc != 2)
	{	printf ("Usage : %s <test>\n", argv [0]) ;
		printf ("    Where <test> is one of the following:\n") ;
		printf ("           alac        - test CAF/ALAC file functions\n") ;
		printf ("           all         - perform all tests\n") ;
		exit (1) ;
		} ;

	for (k = 0 ; k < ARRAY_LEN (short_data) ; k++)
	{	int value = k / 32 ;
		int_data [k] = (value & 1 ? -1 : 1) * value ;
		short_data [k] = int_data [k] ;
		float_data [k] = int_data [k] / 32000.0f ;
		double_data [k] = int_data [k] / 32000.0 ;
		}

	do_all = ! strcmp (argv [1], "all") ;

	if (do_all || strcmp (argv [1], "alac") == 0)
	{	short_lrw_test	("alac.caf", SF_FORMAT_CAF | SF_FORMAT_ALAC_16, short_data, ARRAY_LEN (short_data)) ;
		int_lrw_test	("alac.caf", SF_FORMAT_CAF | SF_FORMAT_ALAC_32, int_data, ARRAY_LEN (int_data)) ;
		float_lrw_test	("alac.caf", SF_FORMAT_CAF | SF_FORMAT_ALAC_32, float_data, ARRAY_LEN (float_data)) ;
		double_lrw_test	("alac.caf", SF_FORMAT_CAF | SF_FORMAT_ALAC_32, double_data, ARRAY_LEN (double_data)) ;

		alac_noise_test (SF_FORMAT_ALAC_16, 16) ;
		alac_noise_test (SF_FORMAT_ALAC_20, 20) ;
		alac_noise_test (SF_FORMAT_ALAC_24, 24) ;
		alac_noise_test (SF_FORMAT_ALAC_32, 32) ;

		alac_ffmpeg_test () ;
		} ;

	return 0 ;
} /* main */

/*============================================================================================
 *	Here are the test functions.
 */

static void
short_lrw_test (const char *filename, int filetype, const short * output, int out_len)
{	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	int			k ;
	short		input [BUFFER_LENGTH] ;

	print_test_name ("short_lrw_test", filename) ;

	exit_if_true (BUFFER_LENGTH > out_len, "\n\nLine %d: Bad array length.\n", __LINE__) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.samplerate	= SAMPLE_RATE ;
	sfinfo.frames		= out_len ;
	sfinfo.channels		= 1 ;
	sfinfo.format		= filetype ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;

	test_write_short_or_die (file, 0, output, out_len, __LINE__) ;

	sf_close (file) ;

	memset (input, 0, sizeof (input)) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	exit_if_true (sfinfo.format != filetype, "\n\nLine %d: Returned format incorrect (0x%08X => 0x%08X).\n", __LINE__, filetype, sfinfo.format) ;
	exit_if_true (sfinfo.frames < out_len, "\n\nLine %d: Incorrect number of frames in file (too short). (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, DFT_DATA_LENGTH) ;
	exit_if_true (sfinfo.channels != 1, "\n\nLine %d: Incorrect number of channels in file.\n", __LINE__) ;

	check_log_buffer_or_die (file, __LINE__) ;

	test_read_short_or_die (file, 0, input, out_len, __LINE__) ;

	sf_close (file) ;

	for (k = 0 ; k < out_len ; k++)
		exit_if_true (input [k] != output [k],
			"\n\nLine: %d: Error on input %d, expected %d, got %d\n", __LINE__, k, output [k], input [k]) ;

	puts ("ok") ;
	unlink (filename) ;

	return ;
} /* short_lrw_test */

static void
int_lrw_test (const char *filename, int filetype, const int * output, int out_len)
{	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	int			k ;
	int			input [BUFFER_LENGTH] ;

	print_test_name ("int_lrw_test", filename) ;

	exit_if_true (BUFFER_LENGTH > out_len, "\n\nLine %d: Bad array length.\n", __LINE__) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.samplerate	= SAMPLE_RATE ;
	sfinfo.frames		= out_len ;
	sfinfo.channels		= 1 ;
	sfinfo.format		= filetype ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;

	test_write_int_or_die (file, 0, output, out_len, __LINE__) ;

	sf_close (file) ;

	memset (input, 0, sizeof (input)) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	exit_if_true (sfinfo.format != filetype, "\n\nLine %d: Returned format incorrect (0x%08X => 0x%08X).\n", __LINE__, filetype, sfinfo.format) ;
	exit_if_true (sfinfo.frames < out_len, "\n\nLine %d: Incorrect number of frames in file (too int). (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, DFT_DATA_LENGTH) ;
	exit_if_true (sfinfo.channels != 1, "\n\nLine %d: Incorrect number of channels in file.\n", __LINE__) ;

	check_log_buffer_or_die (file, __LINE__) ;

	test_read_int_or_die (file, 0, input, out_len, __LINE__) ;

	sf_close (file) ;

	for (k = 0 ; k < out_len ; k++)
		exit_if_true (input [k] != output [k],
			"\n\nLine: %d: Error on input %d, expected %d, got %d\n", __LINE__, k, output [k], input [k]) ;

	puts ("ok") ;
	unlink (filename) ;

	return ;
} /* int_lrw_test */

static void
float_lrw_test (const char *filename, int filetype, const float * output, int out_len)
{	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	int			k ;
	float		input [BUFFER_LENGTH] ;

	print_test_name ("float_lrw_test", filename) ;

	exit_if_true (BUFFER_LENGTH > out_len, "\n\nLine %d: Bad array length.\n", __LINE__) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.samplerate	= SAMPLE_RATE ;
	sfinfo.frames		= out_len ;
	sfinfo.channels		= 1 ;
	sfinfo.format		= filetype ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;

	test_write_float_or_die (file, 0, output, out_len, __LINE__) ;

	sf_close (file) ;

	memset (input, 0, sizeof (input)) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	exit_if_true (sfinfo.format != filetype, "\n\nLine %d: Returned format incorrect (0x%08X => 0x%08X).\n", __LINE__, filetype, sfinfo.format) ;
	exit_if_true (sfinfo.frames < out_len, "\n\nLine %d: Incorrect number of frames in file (too float). (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, DFT_DATA_LENGTH) ;
	exit_if_true (sfinfo.channels != 1, "\n\nLine %d: Incorrect number of channels in file.\n", __LINE__) ;

	check_log_buffer_or_die (file, __LINE__) ;

	test_read_float_or_die (file, 0, input, out_len, __LINE__) ;

	sf_close (file) ;

	for (k = 0 ; k < out_len ; k++)
		exit_if_true (fabs (input [k] - output [k]) > 0.00001,
			"\n\nLine: %d: Error on input %d, expected %f, got %f\n", __LINE__, k, output [k], input [k]) ;

	puts ("ok") ;
	unlink (filename) ;

	return ;
} /* float_lrw_test */

static void
double_lrw_test (const char *filename, int filetype, const double * output, int out_len)
{	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	int			k ;
	double		input [BUFFER_LENGTH] ;

	print_test_name ("double_lrw_test", filename) ;

	exit_if_true (BUFFER_LENGTH > out_len, "\n\nLine %d: Bad array length.\n", __LINE__) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.samplerate	= SAMPLE_RATE ;
	sfinfo.frames		= out_len ;
	sfinfo.channels		= 1 ;
	sfinfo.format		= filetype ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;

	test_write_double_or_die (file, 0, output, out_len, __LINE__) ;

	sf_close (file) ;

	memset (input, 0, sizeof (input)) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	exit_if_true (sfinfo.format != filetype, "\n\nLine %d: Returned format incorrect (0x%08X => 0x%08X).\n", __LINE__, filetype, sfinfo.format) ;
	exit_if_true (sfinfo.frames < out_len, "\n\nLine %d: Incorrect number of frames in file (too double). (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, DFT_DATA_LENGTH) ;
	exit_if_true (sfinfo.channels != 1, "\n\nLine %d: Incorrect number of channels in file.\n", __LINE__) ;

	check_log_buffer_or_die (file, __LINE__) ;

	test_read_double_or_die (file, 0, input, out_len, __LINE__) ;

	sf_close (file) ;

	for (k = 0 ; k < out_len ; k++)
		exit_if_true (fabs (input [k] - output [k]) > 0.00001,
			"\n\nLine: %d: Error on input %d, expected %f, got %f\n", __LINE__, k, output [k], input [k]) ;

	puts ("ok") ;
	unlink (filename) ;

	return ;
} /* double_lrw_test */


/*
** White noise does not compress, so the encoder writes every packet as an
** uncompressed "escape" frame, a path the smooth data above never reaches.
*/
static void
alac_noise_test (int filetype, int bits)
{	static int	output [BUFFER_LENGTH], input [BUFFER_LENGTH] ;
	const uint32_t mask = 0xFFFFFFFFu << (32 - bits) ;
	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	char		filename [32] ;
	uint32_t	x = 0x12345678 ;
	int			channels, frames, k ;

	/* xorshift32, any non-zero seed will do. */
	for (k = 0 ; k < BUFFER_LENGTH ; k++)
	{	x ^= x << 13 ;
		x ^= x >> 17 ;
		x ^= x << 5 ;
		output [k] = (int) (x & mask) ;
		} ;

	for (channels = 1 ; channels <= 2 ; channels++)
	{	frames = BUFFER_LENGTH / channels ;
		snprintf (filename, sizeof (filename), "alac_noise_%d_%dch.caf", bits, channels) ;
		print_test_name ("alac_noise_test", filename) ;

		memset (&sfinfo, 0, sizeof (sfinfo)) ;
		sfinfo.samplerate	= SAMPLE_RATE ;
		sfinfo.channels		= channels ;
		sfinfo.format		= SF_FORMAT_CAF | filetype ;

		file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
		test_writef_int_or_die (file, 0, output, frames, __LINE__) ;
		sf_close (file) ;

		memset (input, 0, sizeof (input)) ;

		file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
		exit_if_true (sfinfo.frames != frames, "\n\nLine %d: Incorrect number of frames in file (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, frames) ;
		check_log_buffer_or_die (file, __LINE__) ;
		test_readf_int_or_die (file, 0, input, frames, __LINE__) ;
		sf_close (file) ;

		for (k = 0 ; k < frames * channels ; k++)
			exit_if_true (input [k] != output [k],
				"\n\nLine: %d: Error on input %d, expected 0x%08X, got 0x%08X\n", __LINE__, k, (unsigned) output [k], (unsigned) input [k]) ;

		puts ("ok") ;
		unlink (filename) ;
		} ;
} /* alac_noise_test */

/*
** 16 stereo frames of 24 bit ALAC in CAF, written by ffmpeg with:
**   ffmpeg -f lavfi -i "aevalsrc=exprs=sin(1000*t)|-sin(300*t):s=8000:d=0.002" \
**     -c:a alac -sample_fmt s32p -bits_per_raw_sample 24 -fflags +bitexact -map_metadata -1 out.caf
** ffmpeg sets the 'desc' format flags to 0 instead of the bit depth and wraps
** the magic cookie in 'frma' and 'alac' atoms. The samples are ffmpeg's own
** decode of the file.
*/
static const unsigned char ffmpeg_alac_24 [293] =
{	0x63, 0x61, 0x66, 0x66, 0x00, 0x01, 0x00, 0x00, 0x64, 0x65, 0x73, 0x63,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20, 0x40, 0xBF, 0x40, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x61, 0x6C, 0x61, 0x63, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x02,
	0x00, 0x00, 0x00, 0x00, 0x63, 0x68, 0x61, 0x6E, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x0C, 0x00, 0x65, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x6B, 0x75, 0x6B, 0x69, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x30, 0x00, 0x00, 0x00, 0x0C, 0x66, 0x72, 0x6D, 0x61,
	0x61, 0x6C, 0x61, 0x63, 0x00, 0x00, 0x00, 0x24, 0x61, 0x6C, 0x61, 0x63,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x18, 0x28, 0x0A,
	0x0E, 0x02, 0x00, 0x00, 0x00, 0x00, 0x60, 0x04, 0x00, 0x05, 0xDC, 0x00,
	0x00, 0x00, 0x1F, 0x40, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x6C, 0x00, 0x00, 0x00, 0x00, 0x20, 0x00, 0x12, 0x00,
	0x00, 0x00, 0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F, 0xEA, 0xAF,
	0xF6, 0x66, 0xF8, 0x3F, 0x55, 0xDD, 0xEC, 0xD1, 0x68, 0x5D, 0xC4, 0x09,
	0xE3, 0x42, 0xBC, 0x7A, 0xBB, 0xA1, 0xD9, 0xBE, 0x6C, 0x95, 0xC8, 0xEF,
	0xD0, 0x47, 0xDE, 0xAE, 0x7F, 0xE1, 0xC6, 0xE2, 0x80, 0xC4, 0x7D, 0xBB,
	0xBD, 0x91, 0xB0, 0xD7, 0x6A, 0xA5, 0xB4, 0x58, 0xC8, 0xE6, 0xFB, 0x03,
	0xAB, 0x3B, 0x1E, 0xF2, 0xF0, 0xA7, 0xA2, 0x3B, 0xF6, 0xFB, 0x1B, 0xCF,
	0x99, 0x5E, 0x8E, 0xFF, 0x5B, 0xD5, 0x90, 0xA6, 0x18, 0xFF, 0x9F, 0xBF,
	0x88, 0x15, 0xB8, 0xFB, 0xE6, 0x81, 0x7F, 0xB0, 0x80, 0xF4, 0x3E, 0xF7,
	0x77, 0x79, 0x79, 0xC0, 0x70, 0x61, 0x6B, 0x74, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x19, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x0F, 0xF0, 0x68
	} ;

static const int ffmpeg_alac_24_samples [32] =
{	0, 0, 267736832, -80512000, 531295744, -160910336,
	786564096, -241082880, 1029558272, -320915968, 1256486656, -400298240,
	1463808000, -479117312, 1648286976, -557262848, 1807045120, -634625024,
	1937604864, -711094528, 2037928704, -786564352, 2106451712, -860928256,
	2142104064, -934081536, 2144329472, -1005921280, 2113093632, -1076346880,
	2048883456, -1145259008
	} ;

static void
alac_ffmpeg_test (void)
{	const char	*filename = "alac_ffmpeg.caf" ;
	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	const int	items = ARRAY_LEN (ffmpeg_alac_24_samples) ;
	int			input [ARRAY_LEN (ffmpeg_alac_24_samples)], k ;

	print_test_name ("alac_ffmpeg_test", filename) ;

	dump_data_to_file (filename, ffmpeg_alac_24, sizeof (ffmpeg_alac_24)) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	exit_if_true (sfinfo.format != (SF_FORMAT_CAF | SF_FORMAT_ALAC_24), "\n\nLine %d: Returned format incorrect (0x%08X).\n", __LINE__, sfinfo.format) ;
	exit_if_true (sfinfo.channels != 2, "\n\nLine %d: Incorrect number of channels (%d).\n", __LINE__, sfinfo.channels) ;
	exit_if_true (sfinfo.frames != items / 2, "\n\nLine %d: Incorrect number of frames (%" PRId64 ").\n", __LINE__, sfinfo.frames) ;

	check_log_buffer_or_die (file, __LINE__) ;
	test_read_int_or_die (file, 0, input, items, __LINE__) ;
	sf_close (file) ;

	for (k = 0 ; k < items ; k++)
		exit_if_true (input [k] != ffmpeg_alac_24_samples [k],
			"\n\nLine: %d: Error on input %d, expected %d, got %d\n", __LINE__, k, ffmpeg_alac_24_samples [k], input [k]) ;

	puts ("ok") ;
	unlink (filename) ;
} /* alac_ffmpeg_test */
