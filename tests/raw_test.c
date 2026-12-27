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
#include <math.h>
#include <inttypes.h>

#if HAVE_UNISTD_H
#include <unistd.h>
#else
#include "sf_unistd.h"
#endif

#include <sndfile.h>

#include "utils.h"

#define	BUFFER_LEN		(1 << 10)
#define LOG_BUFFER_SIZE	1024

static	void	raw_offset_test (const char *filename, int typeminor) ;
static	void	bad_raw_test (void) ;
static	void	nms_adpcm_test (void) ;

/* Force the start of this buffer to be double aligned. Sparc-solaris will
** choke if its not.
*/
static	short	data [BUFFER_LEN] ;

int
main (void)
{
	raw_offset_test ("offset.raw", SF_FORMAT_PCM_16) ;
	bad_raw_test () ;
	nms_adpcm_test () ;

	return 0 ;
} /* main */

/*============================================================================================
**	Here are the test functions.
*/

static void
raw_offset_test (const char *filename, int typeminor)
{	SNDFILE		*sndfile ;
	SF_INFO		sfinfo ;
	sf_count_t	start ;
	int			k ;

	print_test_name ("raw_offset_test", filename) ;

	sfinfo.samplerate	= 44100 ;
	sfinfo.format		= SF_FORMAT_RAW | typeminor ;
	sfinfo.channels		= 1 ;
	sfinfo.frames		= 0 ;

	sndfile = test_open_file_or_die (filename, SFM_RDWR, &sfinfo, SF_TRUE, __LINE__) ;

	start = 0 ;
	sf_command (sndfile, SFC_FILE_TRUNCATE, &start, sizeof (start)) ;

	for (k = 0 ; k < BUFFER_LEN ; k++)
		data [k] = k ;
	test_write_short_or_die (sndfile, 0, data, BUFFER_LEN, __LINE__) ;

	sf_close (sndfile) ;

	sndfile = test_open_file_or_die (filename, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	check_log_buffer_or_die (sndfile, __LINE__) ;

	if (ABS (BUFFER_LEN - sfinfo.frames) > 1)
	{	printf ("\n\nLine %d : Incorrect sample count (%" PRId64 " should be %d)\n", __LINE__, sfinfo.frames, BUFFER_LEN) ;
		dump_log_buffer (sndfile) ;
		exit (1) ;
		} ;

	memset (data, 0 , sizeof (data)) ;
	test_read_short_or_die (sndfile, 0, data, BUFFER_LEN, __LINE__) ;
	for (k = 0 ; k < BUFFER_LEN ; k++)
		if (data [k] != k)
			printf ("Error : line %d\n", __LINE__) ;

	/* Set dataoffset to 2 bytes from beginning of file. */
	start = 2 ;
	sf_command (sndfile, SFC_SET_RAW_START_OFFSET, &start, sizeof (start)) ;

	/* Seek to new start */
	test_seek_or_die (sndfile, 0, SEEK_SET, 0, sfinfo.channels, __LINE__) ;

	memset (data, 0 , sizeof (data)) ;
	test_read_short_or_die (sndfile, 0, data, BUFFER_LEN - 1, __LINE__) ;
	for (k = 0 ; k < BUFFER_LEN - 1 ; k++)
		if (data [k] != k + 1)
		{	printf ("Error : line %d\n", __LINE__) ;
			exit (1) ;
			} ;

	/* Set dataoffset to 4 bytes from beginning of file. */
	start = 4 ;
	sf_command (sndfile, SFC_SET_RAW_START_OFFSET, &start, sizeof (start)) ;

	/* Seek to new start */
	test_seek_or_die (sndfile, 0, SEEK_SET, 0, sfinfo.channels, __LINE__) ;

	memset (data, 0 , sizeof (data)) ;
	test_read_short_or_die (sndfile, 0, data, BUFFER_LEN - 2, __LINE__) ;
	for (k = 0 ; k < BUFFER_LEN - 2 ; k++)
		if (data [k] != k + 2)
		{	printf ("Error : line %d\n", __LINE__) ;
			exit (1) ;
			} ;

	/* Set dataoffset back to 0 bytes from beginning of file. */
	start = 0 ;
	sf_command (sndfile, SFC_SET_RAW_START_OFFSET, &start, sizeof (start)) ;

	/* Seek to new start */
	test_seek_or_die (sndfile, 0, SEEK_SET, 0, sfinfo.channels, __LINE__) ;

	memset (data, 0 , sizeof (data)) ;
	test_read_short_or_die (sndfile, 0, data, BUFFER_LEN, __LINE__) ;
	for (k = 0 ; k < BUFFER_LEN ; k++)
		if (data [k] != k)
		{	printf ("Error : line %d\n", __LINE__) ;
			exit (1) ;
			} ;

	sf_close (sndfile) ;
	unlink (filename) ;

	puts ("ok") ;
} /* raw_offset_test */

static void
bad_raw_test (void)
{	FILE		*textfile ;
	SNDFILE		*file ;
	SF_INFO		sfinfo ;
	const char	*errorstr, *filename = "bad.raw" ;

	print_test_name ("bad_raw_test", filename) ;

	if ((textfile = fopen (filename, "w")) == NULL)
	{	printf ("\n\nLine %d : not able to open text file for write.\n", __LINE__) ;
		exit (1) ;
		} ;

	fprintf (textfile, "This is not a valid file.\n") ;
	fclose (textfile) ;

	sfinfo.samplerate	= 44100 ;
	sfinfo.format		= SF_FORMAT_RAW | 0xABCD ;
	sfinfo.channels		= 1 ;

	if ((file = sf_open (filename, SFM_READ, &sfinfo)) != NULL)
	{	printf ("\n\nLine %d : Error, file should not have opened.\n", __LINE__ - 1) ;
		exit (1) ;
		} ;

	errorstr = sf_strerror (file) ;

	if (strstr (errorstr, "Bad format field in SF_INFO struct") == NULL)
	{	printf ("\n\nLine %d : Error bad error string : %s.\n", __LINE__ - 1, errorstr) ;
		exit (1) ;
		} ;

	unlink (filename) ;

	puts ("ok") ;
} /* bad_raw_test */

#define NMS_BLOCK_FRAMES	160
#define NMS_READ_FRAMES		400
#define NMS_SENTINEL		0x5a5a

typedef struct
{	const unsigned char	*buf ;
	sf_count_t			buf_len ;
	sf_count_t			reported_len ;
	sf_count_t			offset ;
	sf_count_t			max_read ;
} NMS_VIO_DATA ;

static sf_count_t
nms_vio_get_filelen (void *user_data)
{	const NMS_VIO_DATA *vio = (const NMS_VIO_DATA *) user_data ;

	return vio->reported_len ;
} /* nms_vio_get_filelen */

static sf_count_t
nms_vio_seek (sf_count_t offset, int whence, void *user_data)
{	NMS_VIO_DATA *vio = (NMS_VIO_DATA *) user_data ;
	sf_count_t pos ;

	switch (whence)
	{	case SEEK_SET :
			pos = offset ;
			break ;
		case SEEK_CUR :
			pos = vio->offset + offset ;
			break ;
		case SEEK_END :
			pos = vio->reported_len + offset ;
			break ;
		default :
			return -1 ;
		} ;

	if (pos < 0)
		return -1 ;

	vio->offset = pos ;
	return vio->offset ;
} /* nms_vio_seek */

static sf_count_t
nms_vio_read (void *ptr, sf_count_t count, void *user_data)
{	NMS_VIO_DATA *vio = (NMS_VIO_DATA *) user_data ;
	sf_count_t avail ;

	if (vio->offset >= vio->buf_len || count <= 0)
		return 0 ;

	avail = vio->buf_len - vio->offset ;
	if (count > avail)
		count = avail ;

	memcpy (ptr, vio->buf + vio->offset, (size_t) count) ;
	vio->offset += count ;
	if (vio->offset > vio->max_read)
		vio->max_read = vio->offset ;

	return count ;
} /* nms_vio_read */

static sf_count_t
nms_vio_tell (void *user_data)
{	const NMS_VIO_DATA *vio = (const NMS_VIO_DATA *) user_data ;

	return vio->offset ;
} /* nms_vio_tell */

static void
nms_adpcm_test (void)
{	static short		wbuf [NMS_BLOCK_FRAMES] ;
	static short		sbuf [NMS_READ_FRAMES] ;
	static int			ibuf [NMS_READ_FRAMES] ;
	static float		fbuf [NMS_READ_FRAMES] ;
	static double		dbuf [NMS_READ_FRAMES] ;
	unsigned char		raw32_buf [128] ;
	unsigned char		wav_buf [512] ;
	SF_VIRTUAL_IO		vio_ops ;
	NMS_VIO_DATA		vio ;
	SNDFILE				*file ;
	SF_INFO				sfinfo ;
	FILE				*fp ;
	sf_count_t			frames, dataend = 0 ;
	size_t				wav_len, raw32_len, pos ;
	const char			*raw16_name = "nms_eof16.raw" ;
	const char			*raw32_name = "nms_eof32.raw" ;
	const char			*wav_name = "nms_trail.wav" ;
	int					k ;

	print_test_name ("nms_adpcm_test", raw16_name) ;

	memset (&vio_ops, 0, sizeof (vio_ops)) ;
	vio_ops.get_filelen = nms_vio_get_filelen ;
	vio_ops.seek = nms_vio_seek ;
	vio_ops.read = nms_vio_read ;
	vio_ops.tell = nms_vio_tell ;

	for (k = 0 ; k < NMS_BLOCK_FRAMES ; k++)
		wbuf [k] = (short) ((k - 80) * 120) ;

	/* 1. Past-EOF read on RAW NMS16 must stop at blocks_total without short read or tail clobber. */
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_16, 8000, 1) ;
	file = test_open_file_or_die (raw16_name, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
	test_writef_short_or_die (file, 0, wbuf, NMS_BLOCK_FRAMES, __LINE__) ;
	sf_close (file) ;

	file = test_open_file_or_die (raw16_name, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		sbuf [k] = NMS_SENTINEL ;
	frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : short read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	check_log_buffer_or_die (file, __LINE__) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (sbuf [k] != NMS_SENTINEL, "\n\nLine %d : short read clobbered tail at %d.\n\n", __LINE__, k) ;
	sf_close (file) ;

	file = test_open_file_or_die (raw16_name, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		ibuf [k] = NMS_SENTINEL ;
	frames = sf_readf_int (file, ibuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : int read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (ibuf [k] != NMS_SENTINEL, "\n\nLine %d : int read clobbered tail at %d.\n\n", __LINE__, k) ;
	sf_close (file) ;

	file = test_open_file_or_die (raw16_name, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		fbuf [k] = (float) NMS_SENTINEL ;
	frames = sf_readf_float (file, fbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : float read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (fbuf [k] != (float) NMS_SENTINEL, "\n\nLine %d : float read clobbered tail at %d.\n\n", __LINE__, k) ;
	sf_close (file) ;

	file = test_open_file_or_die (raw16_name, SFM_READ, &sfinfo, SF_TRUE, __LINE__) ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		dbuf [k] = (double) NMS_SENTINEL ;
	frames = sf_readf_double (file, dbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : double read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (dbuf [k] != (double) NMS_SENTINEL, "\n\nLine %d : double read clobbered tail at %d.\n\n", __LINE__, k) ;
	sf_close (file) ;

	/* 2. WAV NMS16 with trailing metadata chunk must not read past the data chunk. */
	sf_info_setup (&sfinfo, SF_FORMAT_WAV | SF_FORMAT_NMS_ADPCM_16, 8000, 1) ;
	file = test_open_file_or_die (wav_name, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
	test_writef_short_or_die (file, 0, wbuf, NMS_BLOCK_FRAMES, __LINE__) ;
	sf_set_string (file, SF_STR_TITLE, "trailing chunk payload after nms data") ;
	sf_close (file) ;

	fp = fopen (wav_name, "rb") ;
	exit_if_true (fp == NULL, "\n\nLine %d : failed to open %s.\n\n", __LINE__, wav_name) ;
	wav_len = fread (wav_buf, 1, sizeof (wav_buf), fp) ;
	fclose (fp) ;
	exit_if_true (wav_len <= 84 || wav_len >= sizeof (wav_buf), "\n\nLine %d : unexpected WAV length %u.\n\n", __LINE__, (unsigned) wav_len) ;

	for (pos = 12 ; pos + 8 <= wav_len ; pos++)
		if (memcmp (wav_buf + pos, "data", 4) == 0)
		{	sf_count_t chunk_len = (sf_count_t) wav_buf [pos + 4] | ((sf_count_t) wav_buf [pos + 5] << 8)
				| ((sf_count_t) wav_buf [pos + 6] << 16) | ((sf_count_t) wav_buf [pos + 7] << 24) ;
			dataend = (sf_count_t) pos + 8 + chunk_len ;
			break ;
			} ;
	exit_if_true (dataend == 0 || dataend >= (sf_count_t) wav_len, "\n\nLine %d : trailing chunk not found after data.\n\n", __LINE__) ;

	memset (&vio, 0, sizeof (vio)) ;
	vio.buf = wav_buf ;
	vio.buf_len = (sf_count_t) wav_len ;
	vio.reported_len = (sf_count_t) wav_len ;
	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = sf_open_virtual (&vio_ops, SFM_READ, &sfinfo, &vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open_virtual failed : %s.\n\n", __LINE__, sf_strerror (NULL)) ;
	vio.max_read = 0 ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		sbuf [k] = NMS_SENTINEL ;
	frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : WAV read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	exit_if_true (vio.max_read > dataend, "\n\nLine %d : read past data chunk (%" PRId64 " > %" PRId64 ").\n\n", __LINE__, vio.max_read, dataend) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (sbuf [k] != NMS_SENTINEL, "\n\nLine %d : WAV read clobbered tail at %d.\n\n", __LINE__, k) ;
	sf_close (file) ;

	/* 3. Unknown-length (SF_COUNT_MAX) and 64-bit block counts must not overflow or loop past EOF. */
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_32, 8000, 1) ;
	file = test_open_file_or_die (raw32_name, SFM_WRITE, &sfinfo, SF_TRUE, __LINE__) ;
	test_writef_short_or_die (file, 0, wbuf, NMS_BLOCK_FRAMES, __LINE__) ;
	sf_close (file) ;

	fp = fopen (raw32_name, "rb") ;
	exit_if_true (fp == NULL, "\n\nLine %d : failed to open %s.\n\n", __LINE__, raw32_name) ;
	raw32_len = fread (raw32_buf, 1, sizeof (raw32_buf), fp) ;
	fclose (fp) ;
	exit_if_true (raw32_len != 82, "\n\nLine %d : unexpected raw32 length %u.\n\n", __LINE__, (unsigned) raw32_len) ;

	memset (&vio, 0, sizeof (vio)) ;
	vio.buf = raw32_buf ;
	vio.buf_len = (sf_count_t) raw32_len ;
	vio.reported_len = SF_COUNT_MAX ;
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_32, 8000, 1) ;
	file = sf_open_virtual (&vio_ops, SFM_READ, &sfinfo, &vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : SF_COUNT_MAX raw32 open failed : %s.\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != SF_COUNT_MAX, "\n\nLine %d : expected SF_COUNT_MAX frames, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;
	for (k = 0 ; k < NMS_READ_FRAMES ; k++)
		sbuf [k] = NMS_SENTINEL ;
	frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : SF_COUNT_MAX read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
	for (k = NMS_BLOCK_FRAMES ; k < NMS_READ_FRAMES ; k++)
		exit_if_true (sbuf [k] != NMS_SENTINEL, "\n\nLine %d : SF_COUNT_MAX read clobbered tail at %d.\n\n", __LINE__, k) ;
	frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
	exit_if_true (frames != 0, "\n\nLine %d : expected 0 frames at EOF, got %" PRId64 ".\n\n", __LINE__, frames) ;
	sf_close (file) ;

	/* 64-bit block count > INT_MAX and saturating frame count > SF_COUNT_MAX. */
	memset (&vio, 0, sizeof (vio)) ;
	vio.buf = raw32_buf ;
	vio.buf_len = 42 ;
	vio.reported_len = ((sf_count_t) 1 << 31) * 42 ;
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_16, 8000, 1) ;
	file = sf_open_virtual (&vio_ops, SFM_READ, &sfinfo, &vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : >INT_MAX block count open failed : %s.\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != ((sf_count_t) 1 << 31) * NMS_BLOCK_FRAMES,
		"\n\nLine %d : unexpected 64-bit frame count %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;
	sf_close (file) ;

	vio.offset = 0 ;
	vio.reported_len = (SF_COUNT_MAX / NMS_BLOCK_FRAMES + 4) * 42 ;
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_16, 8000, 1) ;
	file = sf_open_virtual (&vio_ops, SFM_READ, &sfinfo, &vio) ;
	exit_if_true (file == NULL, "\n\nLine %d : saturating frame count open failed : %s.\n\n", __LINE__, sf_strerror (NULL)) ;
	exit_if_true (sfinfo.frames != SF_COUNT_MAX, "\n\nLine %d : expected saturated SF_COUNT_MAX, got %" PRId64 ".\n\n", __LINE__, sfinfo.frames) ;
	sf_close (file) ;

#if (! OS_IS_WIN32 && ! defined __OS2__ && HAVE_PIPE)
	{	int fds [2] ;

		exit_if_true (pipe (fds) != 0, "\n\nLine %d : pipe() failed.\n\n", __LINE__) ;
		exit_if_true (write (fds [1], raw32_buf, raw32_len) != (ssize_t) raw32_len, "\n\nLine %d : pipe write failed.\n\n", __LINE__) ;
		close (fds [1]) ;

		sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_32, 8000, 1) ;
		file = sf_open_fd (fds [0], SFM_READ, &sfinfo, SF_TRUE) ;
		exit_if_true (file == NULL, "\n\nLine %d : pipe open failed : %s.\n\n", __LINE__, sf_strerror (NULL)) ;
		exit_if_true (sfinfo.frames != SF_COUNT_MAX, "\n\nLine %d : pipe frames %" PRId64 " != SF_COUNT_MAX.\n\n", __LINE__, sfinfo.frames) ;
		frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
		exit_if_true (frames != NMS_BLOCK_FRAMES, "\n\nLine %d : pipe read returned %" PRId64 " != %d.\n\n", __LINE__, frames, NMS_BLOCK_FRAMES) ;
		frames = sf_readf_short (file, sbuf, NMS_READ_FRAMES) ;
		exit_if_true (frames != 0, "\n\nLine %d : pipe EOF read returned %" PRId64 " != 0.\n\n", __LINE__, frames) ;
		sf_close (file) ;
		} ;
#endif

	/* 4. SFM_RDWR is unsupported by NMS ADPCM and must fail cleanly. */
	sf_info_setup (&sfinfo, SF_FORMAT_RAW | SF_FORMAT_NMS_ADPCM_16, 8000, 1) ;
	file = sf_open (raw16_name, SFM_RDWR, &sfinfo) ;
	exit_if_true (file != NULL, "\n\nLine %d : RAW NMS ADPCM SFM_RDWR should fail.\n\n", __LINE__) ;
	exit_if_true (strstr (sf_strerror (NULL), "read/write") == NULL,
		"\n\nLine %d : unexpected SFM_RDWR error : %s.\n\n", __LINE__, sf_strerror (NULL)) ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	file = sf_open (wav_name, SFM_RDWR, &sfinfo) ;
	exit_if_true (file != NULL, "\n\nLine %d : WAV NMS ADPCM SFM_RDWR should fail.\n\n", __LINE__) ;
	exit_if_true (strstr (sf_strerror (NULL), "read/write") == NULL,
		"\n\nLine %d : unexpected WAV SFM_RDWR error : %s.\n\n", __LINE__, sf_strerror (NULL)) ;

	unlink (raw16_name) ;
	unlink (raw32_name) ;
	unlink (wav_name) ;

	puts ("ok") ;
} /* nms_adpcm_test */

