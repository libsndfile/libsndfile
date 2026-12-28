/*
** Copyright (C) 2002-2014 Erik de Castro Lopo <erikd@mega-nerd.com>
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
#include <limits.h>
#include <inttypes.h>
#include <math.h>

#if HAVE_UNISTD_H
#include <unistd.h>
#else
#include "sf_unistd.h"
#endif

#include <sndfile.h>

#include "utils.h"

#define	BUFFER_SIZE		(10000)

#ifndef		M_PI
#define		M_PI		3.14159265358979323846264338
#endif

static	void	dwvw_test (const char *filename, int format, int bit_width) ;
static	void	read_past_end_test (const char *filename, int format) ;
static	void	dwvw_eof_test (void) ;
static	void	dwvw_aiff_chunk_bound_test (const char *filename, int format) ;
static	void	dwvw_byterate_test (void) ;

int
main (void)
{
	dwvw_test ("dwvw12.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_12, 12) ;
	dwvw_test ("dwvw16.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_16, 16) ;
	dwvw_test ("dwvw24.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_24, 24) ;

	read_past_end_test ("dwvw12.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_12) ;
	read_past_end_test ("dwvw16.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_16) ;
	read_past_end_test ("dwvw24.raw", SF_FORMAT_RAW | SF_FORMAT_DWVW_24) ;
	read_past_end_test ("vox_adpcm.raw", SF_FORMAT_RAW | SF_FORMAT_VOX_ADPCM) ;

	dwvw_eof_test () ;
	dwvw_aiff_chunk_bound_test ("dwvw16_trail.aifc", SF_FORMAT_AIFF | SF_FORMAT_DWVW_16) ;
	dwvw_aiff_chunk_bound_test ("dwvw24_trail.aifc", SF_FORMAT_AIFF | SF_FORMAT_DWVW_24) ;
	dwvw_byterate_test () ;

	return 0 ;
} /* main */

static void
dwvw_test (const char *filename, int format, int bit_width)
{	static	int		write_buf [BUFFER_SIZE] ;
	static	int		read_buf [BUFFER_SIZE] ;

	SNDFILE	*file ;
	SF_INFO sfinfo ;
	double 	value ;
	int		k, bit_mask ;

	srand (123456) ;

	/* Only want to grab the top bit_width bits. */
	bit_mask = arith_shift_left (-1, 32 - bit_width) ;

	print_test_name ("dwvw_test", filename) ;

	sf_info_setup (&sfinfo, format, 44100, 1) ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;

	/* Generate random.frames. */
	for (k = 0 ; k < BUFFER_SIZE / 2 ; k++)
	{	value = 0x7FFFFFFF * sin (123.0 / sfinfo.samplerate * 2 * k * M_PI) ;
		write_buf [k] = bit_mask & lrint (value) ;
		} ;

	for ( ; k < BUFFER_SIZE ; k++)
		write_buf [k] = bit_mask & (arith_shift_left (rand (), 11) ^ (rand () >> 11)) ;

	sf_write_int (file, write_buf, BUFFER_SIZE) ;
	sf_close (file) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;

	if ((k = (int) sf_read_int (file, read_buf, BUFFER_SIZE)) != BUFFER_SIZE)
	{	printf ("Error (line %d) : Only read %d/%d.frames.\n", __LINE__, k, BUFFER_SIZE) ;
		exit (1) ;
		}

	for (k = 0 ; k < BUFFER_SIZE ; k++)
	{	if (read_buf [k] != write_buf [k])
		{	printf ("Error (line %d) : %d != %d at position %d/%d\n", __LINE__,
				write_buf [k] >> (32 - bit_width), read_buf [k] >> (32 - bit_width),
				k, BUFFER_SIZE) ;
			oct_save_int (write_buf, read_buf, BUFFER_SIZE) ;
			exit (1) ;
			} ;
		} ;

	sf_close (file) ;

	unlink (filename) ;
	printf ("ok\n") ;

	return ;
} /* dwvw_test */

/*
**	When a read asks for more frames than the file contains, the decoder
**	produces fewer frames than requested. The short/float/double readers
**	decode into a stack buffer and then convert it; they must convert only
**	the frames the decoder actually produced, never the whole request, or
**	the uninitialised tail of the stack buffer leaks into the caller's
**	buffer past the returned frame count.
*/

#define	PE_WRITE_FRAMES		100
#define	PE_READ_FRAMES		400
#define	PE_SENTINEL			0x5a5a

static void
read_past_end_test (const char *filename, int format)
{	static short	wbuf [PE_WRITE_FRAMES] ;
	static short	sbuf [PE_READ_FRAMES] ;
	static int		ibuf [PE_READ_FRAMES] ;
	static float	fbuf [PE_READ_FRAMES] ;
	static double	dbuf [PE_READ_FRAMES] ;

	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	sf_count_t	frames ;
	int			k, is_vox ;

	print_test_name ("read_past_end_test", filename) ;

	is_vox = (format & SF_FORMAT_SUBMASK) == SF_FORMAT_VOX_ADPCM ;

	sf_info_setup (&sfinfo, format, 44100, 1) ;

	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < PE_WRITE_FRAMES ; k++)
		wbuf [k] = (short) (k * 101) ;
	test_writef_short_or_die (file, 0, wbuf, PE_WRITE_FRAMES, __LINE__) ;
	sf_close (file) ;

	/*
	**	Exercise the conversion readers. The dwvw int reader and the vox
	**	short reader decode straight into the caller's buffer, so for each
	**	format test the integer width that goes through the stack buffer.
	*/
	if (is_vox)
	{	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
		for (k = 0 ; k < PE_READ_FRAMES ; k++)
			ibuf [k] = PE_SENTINEL ;
		frames = sf_readf_int (file, ibuf, PE_READ_FRAMES) ;
		for (k = (int) frames ; k < PE_READ_FRAMES ; k++)
			exit_if_true (ibuf [k] != PE_SENTINEL,
				"\n\nLine %d : int read wrote past returned frame count %d at %d.\n\n", __LINE__, (int) frames, k) ;
		sf_close (file) ;
		}
	else
	{	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
		for (k = 0 ; k < PE_READ_FRAMES ; k++)
			sbuf [k] = PE_SENTINEL ;
		frames = sf_readf_short (file, sbuf, PE_READ_FRAMES) ;
		for (k = (int) frames ; k < PE_READ_FRAMES ; k++)
			exit_if_true (sbuf [k] != PE_SENTINEL,
				"\n\nLine %d : short read wrote past returned frame count %d at %d.\n\n", __LINE__, (int) frames, k) ;
		sf_close (file) ;
		} ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < PE_READ_FRAMES ; k++)
		fbuf [k] = PE_SENTINEL ;
	frames = sf_readf_float (file, fbuf, PE_READ_FRAMES) ;
	for (k = (int) frames ; k < PE_READ_FRAMES ; k++)
		exit_if_true (fbuf [k] != (float) PE_SENTINEL,
			"\n\nLine %d : float read wrote past returned frame count %d at %d.\n\n", __LINE__, (int) frames, k) ;
	sf_close (file) ;

	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < PE_READ_FRAMES ; k++)
		dbuf [k] = PE_SENTINEL ;
	frames = sf_readf_double (file, dbuf, PE_READ_FRAMES) ;
	for (k = (int) frames ; k < PE_READ_FRAMES ; k++)
		exit_if_true (dbuf [k] != (double) PE_SENTINEL,
			"\n\nLine %d : double read wrote past returned frame count %d at %d.\n\n", __LINE__, (int) frames, k) ;
	sf_close (file) ;

	unlink (filename) ;
	printf ("ok\n") ;

	return ;
} /* read_past_end_test */

typedef struct
{	const unsigned char *data ;
	sf_count_t len ;
	sf_count_t pos ;
	sf_count_t reported_len ;
} DWVW_VIO ;

static sf_count_t
dwvw_vio_get_filelen (void *user_data)
{	const DWVW_VIO *vio = (const DWVW_VIO *) user_data ;
	return vio->reported_len ;
} /* dwvw_vio_get_filelen */

static sf_count_t
dwvw_vio_seek (sf_count_t offset, int whence, void *user_data)
{	DWVW_VIO *vio = (DWVW_VIO *) user_data ;
	sf_count_t new_pos = vio->pos ;

	switch (whence)
	{	case SEEK_SET :
			new_pos = offset ;
			break ;
		case SEEK_CUR :
			new_pos = vio->pos + offset ;
			break ;
		case SEEK_END :
			new_pos = vio->len + offset ;
			break ;
		default :
			return -1 ;
		} ;

	if (new_pos < 0 || new_pos > vio->len)
		return -1 ;

	vio->pos = new_pos ;
	return vio->pos ;
} /* dwvw_vio_seek */

static sf_count_t
dwvw_vio_read (void *ptr, sf_count_t count, void *user_data)
{	DWVW_VIO *vio = (DWVW_VIO *) user_data ;
	sf_count_t avail ;

	if (count <= 0 || vio->pos >= vio->len)
		return 0 ;

	avail = vio->len - vio->pos ;
	if (count > avail)
		count = avail ;

	memcpy (ptr, vio->data + vio->pos, (size_t) count) ;
	vio->pos += count ;
	return count ;
} /* dwvw_vio_read */

static sf_count_t
dwvw_vio_tell (void *user_data)
{	const DWVW_VIO *vio = (const DWVW_VIO *) user_data ;
	return vio->pos ;
} /* dwvw_vio_tell */

static void
dwvw_eof_test (void)
{	static const unsigned char loop_24 [2] = { 0xDF, 0x00 } ;
	static const unsigned char sign_eof_24 [2] = { 0xF0, 0x00 } ;
	static const unsigned char trunc_5 [2] = { 0xF8, 0x00 } ;
	static const unsigned char exact_8 [1] = { 0xFF } ;
	static const int formats [3] =
	{	SF_FORMAT_RAW | SF_FORMAT_DWVW_12,
		SF_FORMAT_RAW | SF_FORMAT_DWVW_16,
		SF_FORMAT_RAW | SF_FORMAT_DWVW_24,
		} ;

	SF_VIRTUAL_IO vio =
	{	dwvw_vio_get_filelen,
		dwvw_vio_seek,
		dwvw_vio_read,
		NULL,
		dwvw_vio_tell,
		} ;
	DWVW_VIO mv ;
	SNDFILE *file ;
	SF_INFO sfinfo ;
	int ibuf [64] ;
	sf_count_t frames ;
	int k, f ;

	print_test_name (__func__, "dwvw_eof") ;

	/* 2-byte DWVW-24 input used to fabricate zero bits past EOF indefinitely. */
	mv.data = loop_24 ;
	mv.len = SIGNED_SIZEOF (loop_24) ;
	mv.pos = 0 ;
	mv.reported_len = mv.len ;

	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_DWVW_24, 44100, 1) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != 2,
		"\n\nLine %d : expected 2 frames for 2-byte DWVW-24 stream, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;

	for (k = 0 ; k < ARRAY_LEN (ibuf) ; k++)
		ibuf [k] = PE_SENTINEL ;
	frames = sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) ;
	exit_if_true (frames != 2,
		"\n\nLine %d : expected 2 decoded frames, got %" PRId64 ".\n\n", __LINE__, frames) ;
	for (k = 2 ; k < ARRAY_LEN (ibuf) ; k++)
		exit_if_true (ibuf [k] != PE_SENTINEL,
			"\n\nLine %d : read modified buffer past EOF at index %d.\n\n", __LINE__, k) ;
	exit_if_true (sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) != 0,
		"\n\nLine %d : second read after EOF did not return 0.\n\n", __LINE__) ;
	sf_close (file) ;

	/* EOF right before DWM sign bit (4 ones + 12 zeros in 2 bytes). */
	mv.data = sign_eof_24 ;
	mv.len = SIGNED_SIZEOF (sign_eof_24) ;
	mv.pos = 0 ;
	mv.reported_len = mv.len ;

	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_DWVW_24, 44100, 1) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != 4,
		"\n\nLine %d : expected 4 frames before sign-bit EOF, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;
	frames = sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) ;
	exit_if_true (frames != 4,
		"\n\nLine %d : read %" PRId64 " frames instead of 4 before sign-bit EOF.\n\n", __LINE__, frames) ;
	sf_close (file) ;

	/* Truncated mid-codeword and exact byte-aligned EOF across 12/16/24-bit. */
	for (f = 0 ; f < ARRAY_LEN (formats) ; f++)
	{	mv.data = trunc_5 ;
		mv.len = SIGNED_SIZEOF (trunc_5) ;
		mv.pos = 0 ;
		mv.reported_len = mv.len ;

		sf_info_setup (&sfinfo, formats [f], 44100, 1) ;
		file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
		exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
		exit_if_true (sfinfo.frames != 5,
			"\n\nLine %d : format %d expected 5 frames, got %" PRId64 ".\n\n", __LINE__, f, sfinfo.frames) ;
		frames = sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) ;
		exit_if_true (frames != 5,
			"\n\nLine %d : format %d read %" PRId64 " frames instead of 5.\n\n", __LINE__, f, frames) ;
		exit_if_true (sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) != 0,
			"\n\nLine %d : format %d second read after EOF did not return 0.\n\n", __LINE__, f) ;
		sf_close (file) ;

		mv.data = exact_8 ;
		mv.len = SIGNED_SIZEOF (exact_8) ;
		mv.pos = 0 ;
		mv.reported_len = mv.len ;

		sf_info_setup (&sfinfo, formats [f], 44100, 1) ;
		file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
		exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
		exit_if_true (sfinfo.frames != 8,
			"\n\nLine %d : format %d expected 8 frames, got %" PRId64 ".\n\n", __LINE__, f, sfinfo.frames) ;
		frames = sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) ;
		exit_if_true (frames != 8,
			"\n\nLine %d : format %d read %" PRId64 " frames instead of 8.\n\n", __LINE__, f, frames) ;
		exit_if_true (sf_seek (file, 0, SEEK_SET) != 0,
			"\n\nLine %d : format %d seek to 0 failed.\n\n", __LINE__, f) ;
		frames = sf_read_int (file, ibuf, ARRAY_LEN (ibuf)) ;
		exit_if_true (frames != 8,
			"\n\nLine %d : format %d post-rewind read %" PRId64 " frames instead of 8.\n\n", __LINE__, f, frames) ;
		sf_close (file) ;
		} ;

	puts ("ok") ;
} /* dwvw_eof_test */

static void
dwvw_aiff_chunk_bound_test (const char *filename, int format)
{	static short wbuf [16] ;
	static short rbuf [512] ;
	unsigned char *filebuf ;
	unsigned char anno [8 + 64] ;
	SNDFILE *file ;
	SF_INFO sfinfo ;
	FILE *fp ;
	sf_count_t base_frames, got ;
	long orig_len, new_len, i ;
	uint32_t form_size ;
	int k ;

	print_test_name (__func__, filename) ;

	for (k = 0 ; k < ARRAY_LEN (wbuf) ; k++)
		wbuf [k] = (short) (k * 100) ;

	sf_info_setup (&sfinfo, format, 44100, 1) ;
	file = test_open_file_or_die (filename, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
	test_write_short_or_die (file, 0, wbuf, ARRAY_LEN (wbuf), __LINE__) ;
	exit_if_true (sf_seek (file, 0, SEEK_SET) != -1,
		"\n\nLine %d : seek to 0 on SFM_WRITE DWVW file should fail.\n\n", __LINE__) ;
	sf_close (file) ;

	/* Load the AIFF file and raise COMM.numSampleFrames so aiff_open() does
	** not mask decoder over-reads past the SSND chunk boundary. */
	fp = fopen (filename, "rb") ;
	exit_if_true (fp == NULL, "\n\nLine %d : fopen failed.\n\n", __LINE__) ;
	exit_if_true (fseek (fp, 0, SEEK_END) != 0, "\n\nLine %d : fseek failed.\n\n", __LINE__) ;
	orig_len = ftell (fp) ;
	exit_if_true (orig_len < 32, "\n\nLine %d : unexpected file size %ld.\n\n", __LINE__, orig_len) ;
	exit_if_true (fseek (fp, 0, SEEK_SET) != 0, "\n\nLine %d : fseek failed.\n\n", __LINE__) ;

	new_len = orig_len + (long) sizeof (anno) ;
	filebuf = malloc ((size_t) new_len) ;
	exit_if_true (filebuf == NULL, "\n\nLine %d : malloc failed.\n\n", __LINE__) ;
	exit_if_true (fread (filebuf, 1, (size_t) orig_len, fp) != (size_t) orig_len,
		"\n\nLine %d : fread failed.\n\n", __LINE__) ;
	fclose (fp) ;

	for (i = 12 ; i + 14 < orig_len ; i++)
	{	if (memcmp (filebuf + i, "COMM", 4) == 0)
		{	filebuf [i + 10] = 0 ;
			filebuf [i + 11] = 0 ;
			filebuf [i + 12] = 0x01 ;
			filebuf [i + 13] = 0xF4 ;
			break ;
			} ;
		} ;

	/* Record the exact decodable frame count from the SSND chunk alone. */
	fp = fopen (filename, "wb") ;
	exit_if_true (fp == NULL, "\n\nLine %d : fopen write failed.\n\n", __LINE__) ;
	exit_if_true (fwrite (filebuf, 1, (size_t) orig_len, fp) != (size_t) orig_len,
		"\n\nLine %d : fwrite failed.\n\n", __LINE__) ;
	fclose (fp) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	base_frames = sfinfo.frames ;
	got = sf_read_short (file, rbuf, ARRAY_LEN (rbuf)) ;
	exit_if_true (got != base_frames,
		"\n\nLine %d : baseline read %" PRId64 " != %" PRId64 ".\n\n", __LINE__, got, base_frames) ;
	sf_close (file) ;

	/* Now append a trailing ANNO chunk after SSND and verify it is never read. */
	memcpy (anno, "ANNO", 4) ;
	anno [4] = 0 ;
	anno [5] = 0 ;
	anno [6] = 0 ;
	anno [7] = 64 ;
	memset (anno + 8, 0xFF, 64) ;
	memcpy (filebuf + orig_len, anno, sizeof (anno)) ;

	form_size = (uint32_t) (new_len - 8) ;
	filebuf [4] = (unsigned char) ((form_size >> 24) & 0xFF) ;
	filebuf [5] = (unsigned char) ((form_size >> 16) & 0xFF) ;
	filebuf [6] = (unsigned char) ((form_size >> 8) & 0xFF) ;
	filebuf [7] = (unsigned char) (form_size & 0xFF) ;

	fp = fopen (filename, "wb") ;
	exit_if_true (fp == NULL, "\n\nLine %d : fopen write failed.\n\n", __LINE__) ;
	exit_if_true (fwrite (filebuf, 1, (size_t) new_len, fp) != (size_t) new_len,
		"\n\nLine %d : fwrite failed.\n\n", __LINE__) ;
	fclose (fp) ;
	free (filebuf) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	exit_if_true (sfinfo.frames != base_frames,
		"\n\nLine %d : trailing ANNO changed frame count from %" PRId64 " to %" PRId64 ".\n\n",
		__LINE__, base_frames, sfinfo.frames) ;
	got = sf_read_short (file, rbuf, ARRAY_LEN (rbuf)) ;
	exit_if_true (got != base_frames,
		"\n\nLine %d : read crossed SSND boundary (got %" PRId64 " vs %" PRId64 ").\n\n",
		__LINE__, got, base_frames) ;
	sf_close (file) ;

	unlink (filename) ;
	puts ("ok") ;
} /* dwvw_aiff_chunk_bound_test */

static void
dwvw_byterate_test (void)
{	static const unsigned char data [2] = { 0xFF, 0xFF } ;
	SF_VIRTUAL_IO vio =
	{	dwvw_vio_get_filelen,
		dwvw_vio_seek,
		dwvw_vio_read,
		NULL,
		dwvw_vio_tell,
		} ;
	DWVW_VIO mv ;
	SNDFILE *file ;
	SF_INFO sfinfo ;
	int byterate ;

	print_test_name (__func__, "dwvw_byterate") ;

	/* Unknown length (SF_COUNT_MAX, as on a pipe) must return -1 without overflow. */
	mv.data = data ;
	mv.len = SIGNED_SIZEOF (data) ;
	mv.pos = 0 ;
	mv.reported_len = SF_COUNT_MAX ;

	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_DWVW_16, 44100, 1) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	byterate = sf_current_byterate (file) ;
	exit_if_true (byterate != -1,
		"\n\nLine %d : unknown-length byterate should be -1, got %d.\n\n", __LINE__, byterate) ;
	sf_close (file) ;

	/* Known length with INT_MAX sample rate: 2 * INT_MAX / 16 fits in int. */
	mv.pos = 0 ;
	mv.reported_len = mv.len ;
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_DWVW_16, INT_MAX, 1) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	byterate = sf_current_byterate (file) ;
	exit_if_true (byterate != (int) (((sf_count_t) 2 * INT_MAX) / 16),
		"\n\nLine %d : unexpected byterate %d.\n\n", __LINE__, byterate) ;
	sf_close (file) ;

	/* Known length with byterate > INT_MAX must return -1. */
	{	static const unsigned char dense [4] = { 0xC0, 0x00, 0x00, 0x00 } ;

		mv.data = dense ;
		mv.len = SIGNED_SIZEOF (dense) ;
		mv.pos = 0 ;
		mv.reported_len = mv.len ;
		sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_DWVW_24, INT_MAX, 1) ;
		file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &mv) ;
		exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
		exit_if_true (sfinfo.frames != 3,
			"\n\nLine %d : expected 3 frames, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;
		byterate = sf_current_byterate (file) ;
		exit_if_true (byterate != -1,
			"\n\nLine %d : overflowing byterate should be -1, got %d.\n\n", __LINE__, byterate) ;
		sf_close (file) ;
		} ;

	puts ("ok") ;
} /* dwvw_byterate_test */

