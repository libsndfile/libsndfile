/*
** Copyright (C) 2026 libsndfile contributors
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

/* Regression test for the integer overflows in the ADPCM seek functions
** (aiff_ima_seek, wavlike_ima_seek and msadpcm_seek). The block/sample
** arithmetic in those functions was done in int, so on files whose frame
** count or data length exceeds INT_MAX, sf_seek () returned a wrapped,
** wrong position (or a negative value) instead of the requested frame.
**
** The test opens virtual files (sf_open_virtual) whose headers describe
** multi-GB ADPCM data while the read callback serves zero-filled blocks,
** so no real multi-GB file is needed. For each format it checks that
** sf_seek (file, frames - 1, SEEK_SET) returns exactly frames - 1.
*/

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <sndfile.h>

#include "utils.h"

/*==============================================================================
** Virtual file: a small in-memory header, followed by zero bytes up to a
** declared total length.
*/

typedef struct
{	unsigned char	header [512] ;
	sf_count_t		header_len ;
	sf_count_t		length ;	/* total virtual file length */
	sf_count_t		offset ;
} VIO_BIG ;

static sf_count_t
vio_get_filelen (void *user_data)
{	VIO_BIG *vf = (VIO_BIG *) user_data ;

	return vf->length ;
} /* vio_get_filelen */

static sf_count_t
vio_seek (sf_count_t offset, int whence, void *user_data)
{	VIO_BIG *vf = (VIO_BIG *) user_data ;

	switch (whence)
	{	case SEEK_SET :
			vf->offset = offset ;
			break ;

		case SEEK_CUR :
			vf->offset += offset ;
			break ;

		case SEEK_END :
			vf->offset = vf->length + offset ;
			break ;
		} ;

	return vf->offset ;
} /* vio_seek */

static sf_count_t
vio_read (void *ptr, sf_count_t count, void *user_data)
{	VIO_BIG *vf = (VIO_BIG *) user_data ;
	unsigned char *buf = (unsigned char *) ptr ;
	sf_count_t avail, k ;

	if (vf->offset >= vf->length)
		return 0 ;

	avail = vf->length - vf->offset ;
	if (count > avail)
		count = avail ;

	memset (buf, 0, (size_t) count) ;
	for (k = 0 ; k < count ; k++)
	{	sf_count_t pos = vf->offset + k ;
		if (pos < vf->header_len)
			buf [k] = vf->header [pos] ;
		} ;

	vf->offset += count ;
	return count ;
} /* vio_read */

static sf_count_t
vio_write (const void *ptr, sf_count_t count, void *user_data)
{	(void) ptr ;
	(void) user_data ;

	return count ;
} /* vio_write */

static sf_count_t
vio_tell (void *user_data)
{	VIO_BIG *vf = (VIO_BIG *) user_data ;

	return vf->offset ;
} /* vio_tell */

/*==============================================================================
** Header construction helpers (explicit endian byte stores).
*/

static void
put_u16le (unsigned char *p, unsigned value)
{	p [0] = (unsigned char) (value & 0xff) ;
	p [1] = (unsigned char) ((value >> 8) & 0xff) ;
} /* put_u16le */

static void
put_u32le (unsigned char *p, sf_count_t value)
{	p [0] = (unsigned char) (value & 0xff) ;
	p [1] = (unsigned char) ((value >> 8) & 0xff) ;
	p [2] = (unsigned char) ((value >> 16) & 0xff) ;
	p [3] = (unsigned char) ((value >> 24) & 0xff) ;
} /* put_u32le */

static void
put_u16be (unsigned char *p, unsigned value)
{	p [0] = (unsigned char) ((value >> 8) & 0xff) ;
	p [1] = (unsigned char) (value & 0xff) ;
} /* put_u16be */

static void
put_u32be (unsigned char *p, sf_count_t value)
{	p [0] = (unsigned char) ((value >> 24) & 0xff) ;
	p [1] = (unsigned char) ((value >> 16) & 0xff) ;
	p [2] = (unsigned char) ((value >> 8) & 0xff) ;
	p [3] = (unsigned char) (value & 0xff) ;
} /* put_u32be */

/* Build a RIFF/WAVE header with the given fmt chunk body and data length. */
static void
make_wav_header (VIO_BIG *vf, const unsigned char *fmt, sf_count_t fmt_len, sf_count_t datalength)
{	unsigned char *p = vf->header ;

	memcpy (p, "RIFF", 4) ; p += 4 ;
	put_u32le (p, 4 + (8 + fmt_len) + (8 + datalength)) ; p += 4 ;
	memcpy (p, "WAVE", 4) ; p += 4 ;
	memcpy (p, "fmt ", 4) ; p += 4 ;
	put_u32le (p, fmt_len) ; p += 4 ;
	memcpy (p, fmt, (size_t) fmt_len) ; p += fmt_len ;
	memcpy (p, "data", 4) ; p += 4 ;
	put_u32le (p, datalength) ; p += 4 ;

	vf->header_len = p - vf->header ;
	vf->length = vf->header_len + datalength ;
	vf->offset = 0 ;
} /* make_wav_header */

/* Build an AIFF-C header with ima4 compression: fixed 34-byte blocks,
** 64 samples per block.
*/
static void
make_aiff_ima_header (VIO_BIG *vf, sf_count_t frames, sf_count_t datalength)
{	static const unsigned char rate_44100 [10] =
		{ 0x40, 0x0e, 0xac, 0x44, 0, 0, 0, 0, 0, 0 } ;
	unsigned char *p = vf->header ;
	sf_count_t comm_len = 2 + 4 + 2 + 10 + 4 + 1 + 4 + 1 ;
	sf_count_t form_len = 4 + (8 + comm_len) + (8 + 8 + datalength) ;

	memcpy (p, "FORM", 4) ; p += 4 ;
	put_u32be (p, form_len) ; p += 4 ;
	memcpy (p, "AIFF", 4) ; p += 4 ;

	memcpy (p, "COMM", 4) ; p += 4 ;
	put_u32be (p, comm_len) ; p += 4 ;
	put_u16be (p, 1) ; p += 2 ;				/* channels */
	put_u32be (p, frames) ; p += 4 ;		/* frame count */
	put_u16be (p, 16) ; p += 2 ;			/* sample size */
	memcpy (p, rate_44100, 10) ; p += 10 ;	/* sample rate */
	memcpy (p, "ima4", 4) ; p += 4 ;		/* compression type */
	*p++ = 4 ;								/* pstring length */
	memcpy (p, "ima4", 4) ; p += 4 ;		/* compression name */
	*p++ = 0 ;								/* pstring pad */

	memcpy (p, "SSND", 4) ; p += 4 ;
	put_u32be (p, datalength + 8) ; p += 4 ;
	put_u32be (p, 0) ; p += 4 ;				/* offset */
	put_u32be (p, 0) ; p += 4 ;				/* block size */

	vf->header_len = p - vf->header ;
	vf->length = vf->header_len + datalength ;
	vf->offset = 0 ;
} /* make_aiff_ima_header */

/*==============================================================================
*/

static void
seek_test (const char *name, VIO_BIG *vf, sf_count_t frames)
{	SF_VIRTUAL_IO vio ;
	SF_INFO info ;
	SNDFILE *file ;
	sf_count_t pos ;
	short buffer [8] ;

	print_test_name (__func__, name) ;

	memset (&info, 0, sizeof (info)) ;
	memset (&vio, 0, sizeof (vio)) ;
	vio.get_filelen = vio_get_filelen ;
	vio.seek = vio_seek ;
	vio.read = vio_read ;
	vio.write = vio_write ;
	vio.tell = vio_tell ;

	file = sf_open_virtual (&vio, SFM_READ, &info, vf) ;
	exit_if_true (file == NULL, "sf_open_virtual failed : %s\n", sf_strerror (NULL)) ;
	exit_if_true (info.frames != frames,
			"frames mismatch : got %lld, expected %lld\n",
			(long long) info.frames, (long long) frames) ;

	pos = sf_seek (file, frames - 1, SEEK_SET) ;
	exit_if_true (pos != frames - 1,
			"sf_seek (frames - 1) returned %lld, expected %lld\n",
			(long long) pos, (long long) (frames - 1)) ;

	pos = sf_seek (file, frames / 2, SEEK_SET) ;
	exit_if_true (pos != frames / 2,
			"sf_seek (frames / 2) returned %lld, expected %lld\n",
			(long long) pos, (long long) (frames / 2)) ;

	pos = sf_seek (file, frames - 1, SEEK_SET) ;
	exit_if_true (pos != frames - 1,
			"second sf_seek (frames - 1) returned %lld, expected %lld\n",
			(long long) pos, (long long) (frames - 1)) ;

	pos = sf_readf_short (file, buffer, 1) ;
	exit_if_true (pos != 1,
			"sf_readf_short at last frame returned %lld, expected 1\n",
			(long long) pos) ;

	sf_close (file) ;
	puts ("ok") ;
} /* seek_test */

int
main (void)
{	VIO_BIG vf ;
	unsigned char fmt [64] ;
	sf_count_t blocks, datalength ;
	int k ;

	/* WAV / IMA ADPCM, mono, ~1.2 GB of data, ~2.4G frames.
	** blockalign = 256 -> samplesperblock = 2 * (256 - 4) + 1 = 505.
	*/
	blocks = 4752475 ;
	datalength = blocks * 256 ;
	memset (fmt, 0, sizeof (fmt)) ;
	put_u16le (fmt + 0, 0x0011) ;			/* WAVE_FORMAT_IMA_ADPCM */
	put_u16le (fmt + 2, 1) ;				/* channels */
	put_u32le (fmt + 4, 44100) ;			/* sample rate */
	put_u32le (fmt + 8, 22500) ;			/* bytes per second */
	put_u16le (fmt + 12, 256) ;				/* blockalign */
	put_u16le (fmt + 14, 4) ;				/* bits per sample */
	put_u16le (fmt + 16, 2) ;				/* extra size */
	put_u16le (fmt + 18, 505) ;				/* samples per block */
	make_wav_header (&vf, fmt, 20, datalength) ;
	seek_test ("wav_ima_adpcm", &vf, blocks * 505) ;

	/* WAV / MS ADPCM, mono, ~3 GB of data, ~5.9G frames.
	** blockalign = 512, samplesperblock = 1012.
	*/
	blocks = 5859375 ;
	datalength = blocks * 512 ;
	memset (fmt, 0, sizeof (fmt)) ;
	put_u16le (fmt + 0, 0x0002) ;			/* WAVE_FORMAT_ADPCM */
	put_u16le (fmt + 2, 1) ;
	put_u32le (fmt + 4, 44100) ;
	put_u32le (fmt + 8, 22500) ;
	put_u16le (fmt + 12, 512) ;
	put_u16le (fmt + 14, 4) ;
	put_u16le (fmt + 16, 32) ;				/* extra size */
	put_u16le (fmt + 18, 1012) ;			/* samples per block */
	put_u16le (fmt + 20, 7) ;				/* coefficient count */
	{	static const short coef [7] [2] =
		{	{ 256, 0 }, { 512, -256 }, { 0, 0 }, { 192, 64 },
			{ 240, 0 }, { 460, -208 }, { 392, -232 }
		} ;
		for (k = 0 ; k < 7 ; k++)
		{	put_u16le (fmt + 22 + 4 * k, (unsigned short) coef [k] [0]) ;
			put_u16le (fmt + 24 + 4 * k, (unsigned short) coef [k] [1]) ;
			} ;
		} ;
	make_wav_header (&vf, fmt, 50, datalength) ;
	seek_test ("wav_ms_adpcm", &vf, blocks * 1012) ;

	/* AIFF-C / IMA ADPCM (ima4), mono, ~1.36 GB of data, ~2.56G frames.
	** Fixed 34-byte blocks, 64 samples per block.
	*/
	blocks = 40000000 ;
	datalength = blocks * 34 ;
	make_aiff_ima_header (&vf, blocks * 64, datalength) ;
	seek_test ("aiff_ima_adpcm", &vf, blocks * 64) ;

	return 0 ;
} /* main */
