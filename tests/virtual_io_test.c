/*
** Copyright (C) 1999-2011 Erik de Castro Lopo <erikd@mega-nerd.com>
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

#include <fcntl.h>
#include <inttypes.h>
#include <math.h>
#include <string.h>
#include <errno.h>
#include <sys/stat.h>

#include <sndfile.h>

#include "utils.h"

static void vio_test (const char *fname, int format) ;
static void vio_empty_chunk_test (void) ;
static void vio_short_read_test (const char *fname, int format) ;
static void vio_paf24_large_seek_test (void) ;

int
main (void)
{
	vio_test ("vio_pcm16.wav", SF_FORMAT_WAV | SF_FORMAT_PCM_16) ;
	vio_test ("vio_pcm24.aiff", SF_FORMAT_AIFF | SF_FORMAT_PCM_24) ;
	vio_test ("vio_float.au", SF_FORMAT_AU | SF_FORMAT_FLOAT) ;
	vio_test ("vio_pcm24.paf", SF_FORMAT_PAF | SF_FORMAT_PCM_24) ;
	vio_empty_chunk_test () ;

	/* One of the two hits the byte swapping path on any host. */
	vio_short_read_test ("pcm16.aiff", SF_FORMAT_AIFF | SF_FORMAT_PCM_16) ;
	vio_short_read_test ("pcm16.wav", SF_FORMAT_WAV | SF_FORMAT_PCM_16) ;
	vio_paf24_large_seek_test () ;

	return 0 ;
} /* main */

/*==============================================================================
*/

typedef struct
{	sf_count_t offset, length ;
	unsigned char data [16 * 1024] ;
} VIO_DATA ;

static sf_count_t
vfget_filelen (void *user_data)
{	VIO_DATA *vf = (VIO_DATA *) user_data ;

	return vf->length ;
} /* vfget_filelen */

static sf_count_t
vfseek (sf_count_t offset, int whence, void *user_data)
{	VIO_DATA *vf = (VIO_DATA *) user_data ;

	switch (whence)
	{	case SEEK_SET :
			vf->offset = offset ;
			break ;

		case SEEK_CUR :
			vf->offset = vf->offset + offset ;
			break ;

		case SEEK_END :
			vf->offset = vf->length + offset ;
			break ;
		default :
			break ;
		} ;

	return vf->offset ;
} /* vfseek */

static sf_count_t
vfread (void *ptr, sf_count_t count, void *user_data)
{	VIO_DATA *vf = (VIO_DATA *) user_data ;

	/*
	**	This will break badly for files over 2Gig in length, but
	**	is sufficient for testing.
	*/
	if (vf->offset + count > vf->length)
		count = vf->length - vf->offset ;

	memcpy (ptr, vf->data + vf->offset, count) ;
	vf->offset += count ;

	return count ;
} /* vfread */

static sf_count_t
vfwrite (const void *ptr, sf_count_t count, void *user_data)
{	VIO_DATA *vf = (VIO_DATA *) user_data ;

	/*
	**	This will break badly for files over 2Gig in length, but
	**	is sufficient for testing.
	*/
	if (vf->offset >= SIGNED_SIZEOF (vf->data))
		return 0 ;

	if (vf->offset + count > SIGNED_SIZEOF (vf->data))
		count = sizeof (vf->data) - vf->offset ;

	memcpy (vf->data + vf->offset, ptr, (size_t) count) ;
	vf->offset += count ;

	if (vf->offset > vf->length)
		vf->length = vf->offset ;

	return count ;
} /* vfwrite */

static sf_count_t
vftell (void *user_data)
{	VIO_DATA *vf = (VIO_DATA *) user_data ;

	return vf->offset ;
} /* vftell */


/*==============================================================================
*/

static void
gen_short_data (short * data, int len, int start)
{	int k ;

	for (k = 0 ; k < len ; k++)
		data [k] = start + k ;
} /* gen_short_data */


static void
check_short_data (short * data, int len, int start, int line)
{	int k ;

	for (k = 0 ; k < len ; k++)
		if (data [k] != start + k)
		{	printf ("\n\nLine %d : data [%d] = %d (should be %d).\n\n", line, k, data [k], start + k) ;
			exit (1) ;
			} ;
} /* gen_short_data */

/*------------------------------------------------------------------------------
*/

static void
vio_test (const char *fname, int format)
{	static VIO_DATA vio_data ;
	static short data [256] ;

	SF_VIRTUAL_IO vio ;
	SNDFILE * file ;
	SF_INFO sfinfo ;

	print_test_name ("virtual i/o test", fname) ;

	/* Set up pointers to the locally defined functions. */
	vio.get_filelen = vfget_filelen ;
	vio.seek = vfseek ;
	vio.read = vfread ;
	vio.write = vfwrite ;
	vio.tell = vftell ;

	/* Set virtual file offset and length to zero. */
	vio_data.offset = 0 ;
	vio_data.length = 0 ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = format ;
	sfinfo.channels = 2 ;
	sfinfo.samplerate = 44100 ;

	if ((file = sf_open_virtual (&vio, SFM_WRITE, &sfinfo, &vio_data)) == NULL)
	{	printf ("\n\nLine %d : sf_open_write failed with error : ", __LINE__) ;
		fflush (stdout) ;
		puts (sf_strerror (NULL)) ;
		exit (1) ;
		} ;

	if (vfget_filelen (&vio_data) < 0)
	{	printf ("\n\nLine %d : vfget_filelen returned negative length.\n\n", __LINE__) ;
		exit (1) ;
		} ;

	gen_short_data (data, ARRAY_LEN (data), 0) ;
	sf_write_short (file, data, ARRAY_LEN (data)) ;

	gen_short_data (data, ARRAY_LEN (data), 1) ;
	sf_write_short (file, data, ARRAY_LEN (data)) ;

	gen_short_data (data, ARRAY_LEN (data), 2) ;
	sf_write_short (file, data, ARRAY_LEN (data)) ;

	sf_close (file) ;

	/* Now test read. */
	memset (&sfinfo, 0, sizeof (sfinfo)) ;

	vio_data.offset = 0 ;

	if ((file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &vio_data)) == NULL)
	{	printf ("\n\nLine %d : sf_open_write failed with error : ", __LINE__) ;
		fflush (stdout) ;
		puts (sf_strerror (NULL)) ;

		dump_data_to_file (fname, vio_data.data, (unsigned int) vio_data.length) ;
		exit (1) ;
		} ;


	sf_read_short (file, data, ARRAY_LEN (data)) ;
	check_short_data (data, ARRAY_LEN (data), 0, __LINE__) ;

	sf_read_short (file, data, ARRAY_LEN (data)) ;
	check_short_data (data, ARRAY_LEN (data), 1, __LINE__) ;

	sf_read_short (file, data, ARRAY_LEN (data)) ;
	check_short_data (data, ARRAY_LEN (data), 2, __LINE__) ;

	sf_close (file) ;

	puts ("ok") ;
} /* vio_test */


static void
vio_empty_chunk_test (void)
{	static VIO_DATA vio_data ;
	static const unsigned char aiff_data [] =
	{	'F' , 'O' , 'R' , 'M' ,
		0x00, 0x00, 0x00, 0x36, /* FORM length */
		'A' , 'I' , 'F' , 'F' ,
		'C' , 'O' , 'M' , 'M' ,
		0x00, 0x00, 0x00, 0x12, /* COMM length */
		0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x40, 0x0E, 0xAC, 0x44,
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		'A' , 'N' , 'N' , 'O' ,
		0x00, 0x00, 0x00, 0x00, /* ANNO length */
		'S' , 'S' , 'N' , 'D' ,
		0x00, 0x00, 0x00, 0x08, /* SSND length */
		0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
		} ;

	SF_VIRTUAL_IO vio ;
	SNDFILE * file ;
	SF_INFO sfinfo ;
	SF_CHUNK_INFO chunk_info ;
	SF_CHUNK_ITERATOR * iterator ;
	unsigned char byte ;
	int err ;

	print_test_name ("virtual i/o test", "empty chunk") ;

	vio.get_filelen = vfget_filelen ;
	vio.seek = vfseek ;
	vio.read = vfread ;
	vio.write = vfwrite ;
	vio.tell = vftell ;

	memcpy (vio_data.data, aiff_data, sizeof (aiff_data)) ;
	vio_data.offset = 0 ;
	vio_data.length = sizeof (aiff_data) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;

	if ((file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &vio_data)) == NULL)
	{	printf ("\n\nLine %d : sf_open_virtual failed with error : ", __LINE__) ;
		fflush (stdout) ;
		puts (sf_strerror (NULL)) ;
		exit (1) ;
		} ;

	memset (&chunk_info, 0, sizeof (chunk_info)) ;
	memcpy (chunk_info.id, "ANNO", 4) ;
	chunk_info.id_size = 4 ;

	if ((iterator = sf_get_chunk_iterator (file, &chunk_info)) == NULL)
	{	printf ("\n\nLine %d : sf_get_chunk_iterator returned NULL.\n\n", __LINE__) ;
		exit (1) ;
		} ;

	chunk_info.data = &byte ;

	if ((err = sf_get_chunk_data (iterator, &chunk_info)) != SF_ERR_NO_ERROR)
	{	printf ("\n\nLine %d : sf_get_chunk_data returned %s.\n\n", __LINE__, sf_error_number (err)) ;
		exit (1) ;
		} ;

	sf_close (file) ;

	puts ("ok") ;
} /* vio_empty_chunk_test */

static void
vio_short_read_test (const char *fname, int format)
{	static VIO_DATA vio_data ;
	static short data [256] ;
	const int items = ARRAY_LEN (data), missing = 100 ;

	SF_VIRTUAL_IO vio ;
	SNDFILE * file ;
	SF_INFO sfinfo ;
	sf_count_t count ;
	int k ;

	print_test_name ("virtual i/o short read test", fname) ;

	vio.get_filelen = vfget_filelen ;
	vio.seek = vfseek ;
	vio.read = vfread ;
	vio.write = vfwrite ;
	vio.tell = vftell ;

	vio_data.offset = 0 ;
	vio_data.length = 0 ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = format ;
	sfinfo.channels = 1 ;
	sfinfo.samplerate = 44100 ;

	file = sf_open_virtual (&vio, SFM_WRITE, &sfinfo, &vio_data) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_WRITE) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	gen_short_data (data, items, 0) ;
	sf_write_short (file, data, items) ;
	sf_close (file) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	vio_data.offset = 0 ;

	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &vio_data) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_READ) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	/* Truncate the data after the header has been parsed, so the codec
	** sees a genuine short read rather than a frame count clamped at open. */
	vio_data.length -= missing * SIGNED_SIZEOF (short) ;

	for (k = 0 ; k < items ; k++)
		data [k] = 0x1234 ;

	count = sf_read_short (file, data, items) ;
	exit_if_true (count != items - missing,
		"\n\nLine %d : sf_read_short returned %d (should be %d).\n\n", __LINE__, (int) count, items - missing) ;
	check_short_data (data, (int) count, 0, __LINE__) ;

	/* The caller's buffer past the returned count must be left alone. */
	for (k = (int) count ; k < items ; k++)
		exit_if_true (data [k] != 0x1234,
			"\n\nLine %d : data [%d] = 0x%04x was modified past the returned count.\n\n", __LINE__, k, data [k] & 0xffff) ;

	sf_close (file) ;

	puts ("ok") ;
} /* vio_short_read_test */

typedef struct
{	sf_count_t offset, length, last_seek ;
	unsigned char header [2048] ;
} LARGE_VIO_DATA ;

static sf_count_t
large_vfget_filelen (void *user_data)
{	LARGE_VIO_DATA *vf = (LARGE_VIO_DATA *) user_data ;

	return vf->length ;
} /* large_vfget_filelen */

static sf_count_t
large_vfseek (sf_count_t offset, int whence, void *user_data)
{	LARGE_VIO_DATA *vf = (LARGE_VIO_DATA *) user_data ;
	sf_count_t new_offset ;

	switch (whence)
	{	case SEEK_SET :
			new_offset = offset ;
			break ;

		case SEEK_CUR :
			new_offset = vf->offset + offset ;
			break ;

		case SEEK_END :
			new_offset = vf->length + offset ;
			break ;

		default :
			return -1 ;
		} ;

	if (new_offset < 0)
		return -1 ;

	vf->offset = new_offset ;
	vf->last_seek = new_offset ;
	return vf->offset ;
} /* large_vfseek */

static sf_count_t
large_vfread (void *ptr, sf_count_t count, void *user_data)
{	LARGE_VIO_DATA *vf = (LARGE_VIO_DATA *) user_data ;
	unsigned char *dst = (unsigned char *) ptr ;
	sf_count_t avail, hdr_copy ;

	if (count <= 0 || vf->offset < 0 || vf->offset >= vf->length)
		return 0 ;

	avail = vf->length - vf->offset ;
	if (count > avail)
		count = avail ;

	if (vf->offset < SIGNED_SIZEOF (vf->header))
	{	hdr_copy = SIGNED_SIZEOF (vf->header) - vf->offset ;
		if (hdr_copy > count)
			hdr_copy = count ;
		memcpy (dst, vf->header + (size_t) vf->offset, (size_t) hdr_copy) ;
		if (count > hdr_copy)
			memset (dst + (size_t) hdr_copy, 0, (size_t) (count - hdr_copy)) ;
		}
	else
		memset (dst, 0, (size_t) count) ;

	vf->offset += count ;
	return count ;
} /* large_vfread */

static sf_count_t
large_vftell (void *user_data)
{	LARGE_VIO_DATA *vf = (LARGE_VIO_DATA *) user_data ;

	return vf->offset ;
} /* large_vftell */

static void
put_be32 (unsigned char *buf, unsigned int val)
{	buf [0] = (unsigned char) ((val >> 24) & 0xff) ;
	buf [1] = (unsigned char) ((val >> 16) & 0xff) ;
	buf [2] = (unsigned char) ((val >> 8) & 0xff) ;
	buf [3] = (unsigned char) (val & 0xff) ;
} /* put_be32 */

static void
init_paf24_header (unsigned char header [2048], int channels)
{	memset (header, 0, 2048) ;
	memcpy (header, " paf", 4) ;
	put_be32 (header + 4, 0) ;		/* version */
	put_be32 (header + 8, 0) ;		/* big endian */
	put_be32 (header + 12, 44100) ;	/* sample rate */
	put_be32 (header + 16, 1) ;		/* PAF_PCM_24 */
	put_be32 (header + 20, (unsigned int) channels) ;
	put_be32 (header + 24, 0) ;		/* source */
} /* init_paf24_header */

static void
vio_paf24_large_seek_test (void)
{	static LARGE_VIO_DATA large_vio ;
	static VIO_DATA rw_vio ;
	static int ibuf [256] ;
	static short sbuf [30] ;
	SF_VIRTUAL_IO vio ;
	SNDFILE *file ;
	SF_INFO sfinfo ;
	sf_count_t pos, count, expected_offset ;

	print_test_name ("virtual i/o paf24 large seek test", "paf24") ;

	memset (&vio, 0, sizeof (vio)) ;
	vio.get_filelen = large_vfget_filelen ;
	vio.seek = large_vfseek ;
	vio.read = large_vfread ;
	vio.tell = large_vftell ;

	/* Multi-channel PAF24 file > 2 GiB: newblock * blocksize exceeds INT_MAX. */
	init_paf24_header (large_vio.header, 256) ;
	large_vio.offset = 0 ;
	large_vio.last_seek = 0 ;
	large_vio.length = (sf_count_t) 2048 + (sf_count_t) 262146 * (32 * 256) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &large_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (256ch paf24) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != (sf_count_t) 2621460,
		"\n\nLine %d : expected 2621460 frames, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;

	pos = sf_seek (file, (sf_count_t) 2621440, SEEK_SET) ;
	expected_offset = (sf_count_t) 2048 + (sf_count_t) 262144 * (32 * 256) ;
	exit_if_true (pos != (sf_count_t) 2621440,
		"\n\nLine %d : sf_seek returned %" PRId64 " (expected 2621440).\n\n", __LINE__, pos) ;
	exit_if_true (large_vio.last_seek != expected_offset,
		"\n\nLine %d : seek byte offset %" PRId64 " != %" PRId64 ".\n\n", __LINE__, large_vio.last_seek, expected_offset) ;

	count = sf_readf_int (file, ibuf, 1) ;
	exit_if_true (count != 1, "\n\nLine %d : sf_readf_int returned %" PRId64 " (expected 1).\n\n", __LINE__, count) ;
	sf_close (file) ;

	/* Mono PAF24 file > 6.9 GiB: 10 * max_blocks exceeds INT_MAX. */
	init_paf24_header (large_vio.header, 1) ;
	large_vio.offset = 0 ;
	large_vio.last_seek = 0 ;
	large_vio.length = (sf_count_t) 2048 + (sf_count_t) 234881025 * 32 ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &large_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (large mono paf24) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != (sf_count_t) 2348810250LL,
		"\n\nLine %d : expected 2348810250 frames, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;

	pos = sf_seek (file, (sf_count_t) 2348810230LL, SEEK_SET) ;
	expected_offset = (sf_count_t) 2048 + (sf_count_t) 234881023 * 32 ;
	exit_if_true (pos != (sf_count_t) 2348810230LL,
		"\n\nLine %d : sf_seek returned %" PRId64 " (expected 2348810230).\n\n", __LINE__, pos) ;
	exit_if_true (large_vio.last_seek != expected_offset,
		"\n\nLine %d : seek byte offset %" PRId64 " != %" PRId64 ".\n\n", __LINE__, large_vio.last_seek, expected_offset) ;

	count = sf_read_int (file, ibuf, 10) ;
	exit_if_true (count != 10, "\n\nLine %d : sf_read_int returned %" PRId64 " (expected 10).\n\n", __LINE__, count) ;
	sf_close (file) ;

	/* Small PAF24 file opened SFM_RDWR: out-of-range SFM_READ seek must fail. */
	vio.get_filelen = vfget_filelen ;
	vio.seek = vfseek ;
	vio.read = vfread ;
	vio.write = vfwrite ;
	vio.tell = vftell ;

	rw_vio.offset = 0 ;
	rw_vio.length = 0 ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = SF_FORMAT_PAF | SF_FORMAT_PCM_24 ;
	sfinfo.channels = 1 ;
	sfinfo.samplerate = 44100 ;

	file = sf_open_virtual (&vio, SFM_WRITE, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_WRITE) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;
	gen_short_data (sbuf, ARRAY_LEN (sbuf), 100) ;
	count = sf_write_short (file, sbuf, ARRAY_LEN (sbuf)) ;
	exit_if_true (count != ARRAY_LEN (sbuf), "\n\nLine %d : short write %" PRId64 ".\n\n", __LINE__, count) ;
	sf_close (file) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	rw_vio.offset = 0 ;
	file = sf_open_virtual (&vio, SFM_RDWR, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_RDWR) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	pos = sf_seek (file, (sf_count_t) 1000000000, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != -1,
		"\n\nLine %d : out-of-range SFM_READ seek returned %" PRId64 " (expected -1).\n\n", __LINE__, pos) ;

	pos = sf_seek (file, 10, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != 10, "\n\nLine %d : valid SFM_READ seek returned %" PRId64 " (expected 10).\n\n", __LINE__, pos) ;
	memset (sbuf, 0, sizeof (sbuf)) ;
	count = sf_read_short (file, sbuf, 10) ;
	exit_if_true (count != 10, "\n\nLine %d : sf_read_short returned %" PRId64 " (expected 10).\n\n", __LINE__, count) ;
	check_short_data (sbuf, 10, 110, __LINE__) ;

	sf_close (file) ;

	/*
	** Partial block buffered in SFM_RDWR: an out-of-range SFM_READ seek must
	** fail without flushing the pending block (avoiding a duplicate block on
	** close), while a valid seek into the buffered samples still succeeds.
	*/
	memset (&rw_vio, 0, sizeof (rw_vio)) ;
	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = SF_FORMAT_PAF | SF_FORMAT_PCM_24 ;
	sfinfo.channels = 1 ;
	sfinfo.samplerate = 44100 ;

	file = sf_open_virtual (&vio, SFM_RDWR, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_RDWR partial) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	gen_short_data (sbuf, 5, 200) ;
	count = sf_write_short (file, sbuf, 5) ;
	exit_if_true (count != 5, "\n\nLine %d : short partial write %" PRId64 ".\n\n", __LINE__, count) ;
	exit_if_true (rw_vio.length != 2048,
		"\n\nLine %d : unexpected length %" PRId64 " after partial write (expected 2048).\n\n", __LINE__, rw_vio.length) ;

	pos = sf_seek (file, (sf_count_t) 1000000000, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != -1,
		"\n\nLine %d : out-of-range SFM_READ seek returned %" PRId64 " (expected -1).\n\n", __LINE__, pos) ;
	exit_if_true (rw_vio.length != 2048,
		"\n\nLine %d : rejected seek flushed partial block (length %" PRId64 " != 2048).\n\n", __LINE__, rw_vio.length) ;

	sf_close (file) ;
	exit_if_true (rw_vio.length != 2048 + 32,
		"\n\nLine %d : final length %" PRId64 " != 2080 after closing partial block.\n\n", __LINE__, rw_vio.length) ;

	/* Valid SFM_READ seek into newly written partial-block samples succeeds. */
	memset (&rw_vio, 0, sizeof (rw_vio)) ;
	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = SF_FORMAT_PAF | SF_FORMAT_PCM_24 ;
	sfinfo.channels = 1 ;
	sfinfo.samplerate = 44100 ;

	file = sf_open_virtual (&vio, SFM_RDWR, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_RDWR buffered) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	gen_short_data (sbuf, 5, 200) ;
	count = sf_write_short (file, sbuf, 5) ;
	exit_if_true (count != 5, "\n\nLine %d : short partial write %" PRId64 ".\n\n", __LINE__, count) ;

	pos = sf_seek (file, 6, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != -1,
		"\n\nLine %d : seek past buffered partial block returned %" PRId64 " (expected -1).\n\n", __LINE__, pos) ;
	exit_if_true (rw_vio.length != 2048,
		"\n\nLine %d : rejected seek past buffered block flushed (length %" PRId64 " != 2048).\n\n", __LINE__, rw_vio.length) ;

	pos = sf_seek (file, 2, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != 2,
		"\n\nLine %d : valid SFM_READ seek into buffered block returned %" PRId64 " (expected 2).\n\n", __LINE__, pos) ;
	sf_close (file) ;

	/* 15 samples (1 full + 5 partial): verify no duplicate flush and accurate readback. */
	memset (&rw_vio, 0, sizeof (rw_vio)) ;
	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	sfinfo.format = SF_FORMAT_PAF | SF_FORMAT_PCM_24 ;
	sfinfo.channels = 1 ;
	sfinfo.samplerate = 44100 ;

	file = sf_open_virtual (&vio, SFM_RDWR, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_RDWR 15) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	gen_short_data (sbuf, 15, 200) ;
	count = sf_write_short (file, sbuf, 15) ;
	exit_if_true (count != 15, "\n\nLine %d : short write %" PRId64 ".\n\n", __LINE__, count) ;
	exit_if_true (rw_vio.length != 2048 + 32,
		"\n\nLine %d : unexpected length %" PRId64 " after 15-sample write (expected 2080).\n\n", __LINE__, rw_vio.length) ;

	pos = sf_seek (file, 1000, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != -1,
		"\n\nLine %d : out-of-range SFM_READ seek returned %" PRId64 " (expected -1).\n\n", __LINE__, pos) ;
	exit_if_true (rw_vio.length != 2048 + 32,
		"\n\nLine %d : rejected seek flushed partial block (length %" PRId64 " != 2080).\n\n", __LINE__, rw_vio.length) ;

	sf_close (file) ;
	exit_if_true (rw_vio.length != 2048 + 64,
		"\n\nLine %d : final length %" PRId64 " != 2112 after closing 15 samples.\n\n", __LINE__, rw_vio.length) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	rw_vio.offset = 0 ;
	file = sf_open_virtual (&vio, SFM_READ, &sfinfo, &rw_vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual (SFM_READ 15) failed : %s\n\n", __LINE__, sf_strerror (NULL)) ;

	pos = sf_seek (file, 0, SEEK_SET | SFM_READ) ;
	exit_if_true (pos != 0, "\n\nLine %d : SFM_READ seek returned %" PRId64 " (expected 0).\n\n", __LINE__, pos) ;
	memset (sbuf, 0, sizeof (sbuf)) ;
	count = sf_read_short (file, sbuf, 15) ;
	exit_if_true (count != 15, "\n\nLine %d : sf_read_short returned %" PRId64 " (expected 15).\n\n", __LINE__, count) ;
	check_short_data (sbuf, 15, 200, __LINE__) ;
	sf_close (file) ;

	puts ("ok") ;
} /* vio_paf24_large_seek_test */
