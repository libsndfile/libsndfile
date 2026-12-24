/*
** Copyright (C) 2026 Deri Haerudi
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

/* Reading FLAC data from an Ogg container.
**
** libsndfile only reads Ogg FLAC, so the test file is written with the FLAC
** reference encoder. The test then checks that the file opens, that it reports
** the number of frames from the STREAMINFO metadata, that the decoded samples
** are the ones that were encoded and that seeking works.
*/

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#if HAVE_UNISTD_H
#include <unistd.h>
#else
#include "sf_unistd.h"
#endif

#include <sndfile.h>

#include "utils.h"

#if HAVE_EXTERNAL_XIPH_LIBS

#include <FLAC/export.h>
#include <FLAC/stream_encoder.h>

#define	SAMPLE_RATE		44100
#define	DATA_LENGTH		4410

static int	buffer [DATA_LENGTH] ;

static void
fill_buffer (void)
{	int k ;

	for (k = 0 ; k < DATA_LENGTH ; k++)
		buffer [k] = (k * 7919) % 32000 - 16000 ;
} /* fill_buffer */

static int
create_ogg_flac (const char *filename)
{	FLAC__StreamEncoder	*encoder ;
	int					ok ;

	encoder = FLAC__stream_encoder_new () ;
	FLAC__stream_encoder_set_channels (encoder, 1) ;
	FLAC__stream_encoder_set_bits_per_sample (encoder, 16) ;
	FLAC__stream_encoder_set_sample_rate (encoder, SAMPLE_RATE) ;

	if (FLAC__stream_encoder_init_ogg_file (encoder, filename, NULL, NULL) != FLAC__STREAM_ENCODER_INIT_STATUS_OK)
	{	printf ("\n\nError : FLAC__stream_encoder_init_ogg_file failed.\n\n") ;
		FLAC__stream_encoder_delete (encoder) ;
		return 0 ;
		} ;

	ok = FLAC__stream_encoder_process_interleaved (encoder, buffer, DATA_LENGTH) ;
	FLAC__stream_encoder_finish (encoder) ;
	FLAC__stream_encoder_delete (encoder) ;

	if (! ok)
	{	printf ("\n\nError : FLAC__stream_encoder_process_interleaved failed.\n\n") ;
		return 0 ;
		} ;

	return 1 ;
} /* create_ogg_flac */

int
main (void)
{	static const char *filename = "ogg_flac_test.oga" ;
	SF_INFO		sfinfo ;
	SNDFILE		*file ;
	int			k, frames ;

	if (! FLAC_API_SUPPORTS_OGG_FLAC)
	{	printf ("\n   This build of libFLAC has no Ogg support, skipping.\n\n") ;
		return 0 ;
		} ;

	fill_buffer () ;

	if (! create_ogg_flac (filename))
		return 1 ;

	memset (&sfinfo, 0, sizeof (sfinfo)) ;
	if ((file = sf_open (filename, SFM_READ, &sfinfo)) == NULL)
	{	printf ("\n\nError : sf_open (%s) failed : %s\n\n", filename, sf_strerror (NULL)) ;
		return 1 ;
		} ;

	if (sfinfo.frames != DATA_LENGTH)
	{	printf ("\n\nError : frame count %" PRId64 ", expected %d.\n\n", sfinfo.frames, DATA_LENGTH) ;
		sf_close (file) ;
		return 1 ;
		} ;

	if (sfinfo.channels != 1 || sfinfo.samplerate != SAMPLE_RATE)
	{	printf ("\n\nError : channels/sample rate not set from STREAMINFO metadata.\n\n") ;
		sf_close (file) ;
		return 1 ;
		} ;

	if ((frames = (int) sf_readf_int (file, buffer, DATA_LENGTH)) != DATA_LENGTH)
	{	printf ("\n\nError : read %d frames, expected %d.\n\n", frames, DATA_LENGTH) ;
		sf_close (file) ;
		return 1 ;
		} ;

	for (k = 0 ; k < DATA_LENGTH ; k++)
	{	int expected = (((k * 7919) % 32000) - 16000) * 65536 ;

		if (buffer [k] != expected)
		{	printf ("\n\nError : sample %d mismatch (%d vs %d).\n\n", k, buffer [k], expected) ;
			sf_close (file) ;
			return 1 ;
			} ;
		} ;

	if (sf_seek (file, DATA_LENGTH / 2, SEEK_SET) != DATA_LENGTH / 2)
	{	printf ("\n\nError : sf_seek failed on Ogg FLAC file.\n\n") ;
		sf_close (file) ;
		return 1 ;
		} ;

	sf_close (file) ;
	unlink (filename) ;

	return 0 ;
} /* main */

#else

int
main (void)
{	printf ("\n   Ogg FLAC support not available in this build, skipping.\n\n") ;
	return 0 ;
} /* main */

#endif
