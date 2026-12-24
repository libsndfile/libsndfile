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

/* Frame counts for files opened through a pipe.
**
** A pipe has no file length: libsndfile sets psf->filelength to SF_COUNT_MAX
** and every data length derived from it is a placeholder, not a measurement.
** A frame count computed from such a placeholder is not a measurement either,
** so for these formats the library has to report SF_COUNT_MAX (unknown)
** instead of a number derived from SF_COUNT_MAX. Opening the formats below
** through a FIFO used to report frame counts of about 2^62, and the VOX ADPCM
** path multiplied SF_COUNT_MAX by two, which overflows a signed sf_count_t.
**
** Every case first writes its source file with libsndfile and checks that the
** frame count is known when that file is opened normally. That control proves
** the file is valid and that the failure below is about the pipe only.
*/

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>

#if HAVE_UNISTD_H
#include <unistd.h>
#endif

#include <sndfile.h>

#include "utils.h"

#if ! OS_IS_WIN32 && HAVE_UNISTD_H

#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>

#define	FRAME_COUNT		1000
#define	SAMPLE_RATE		44100
#define	BUF_LEN			(1 << 20)

typedef struct
{	const char	*name ;
	int			format ;
} PIPE_CASE ;

static int	data [FRAME_COUNT] ;

static void
fill_buffer (void)
{	int k ;

	for (k = 0 ; k < FRAME_COUNT ; k++)
		data [k] = (k * 7919) % 32000 - 16000 ;
} /* fill_buffer */

static void
set_sfinfo (SF_INFO *sfinfo, int format)
{	memset (sfinfo, 0, sizeof (SF_INFO)) ;
	sfinfo->format = format ;
	sfinfo->samplerate = SAMPLE_RATE ;
	sfinfo->channels = 1 ;
	sfinfo->sections = 1 ;
} /* set_sfinfo */

static void
write_source_file (const char *filename, int format)
{	SF_INFO		sfinfo ;
	SNDFILE		*file ;

	set_sfinfo (&sfinfo, format) ;

	file = sf_open (filename, SFM_WRITE, &sfinfo) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open ('%s', SFM_WRITE) failed : %s\n\n", __LINE__, filename, sf_strerror (NULL)) ;

	exit_if_true (sf_writef_int (file, data, FRAME_COUNT) != FRAME_COUNT,
			"\n\nLine %d : short write to '%s'.\n\n", __LINE__, filename) ;

	sf_close (file) ;
} /* write_source_file */

/* Control case: the same bytes opened as a regular file must report the frame
** count that was written.
*/
static void
check_regular_file (const char *filename, int format)
{	SF_INFO		sfinfo ;
	SNDFILE		*file ;

	set_sfinfo (&sfinfo, format) ;

	file = sf_open (filename, SFM_READ, &sfinfo) ;
	exit_if_true (file == NULL, "\n\nLine %d : sf_open ('%s') failed : %s\n\n", __LINE__, filename, sf_strerror (NULL)) ;

	exit_if_true (sfinfo.frames != FRAME_COUNT,
			"\n\nLine %d : '%s' has %" PRId64 " frames, expected %d.\n\n",
			__LINE__, filename, sfinfo.frames, FRAME_COUNT) ;

	sf_close (file) ;
} /* check_regular_file */

/* Copy 'filename' through a FIFO and open the FIFO for reading. The child
** process is the writer, so libsndfile sees a stream of unknown length.
*/
static SNDFILE *
open_through_fifo (const char *filename, const char *fifoname, int format, SF_INFO *sfinfo)
{	static unsigned char buf [BUF_LEN] ;
	FILE	*file ;
	size_t	len, offset ;
	pid_t	pid ;
	int		status, fd ;
	SNDFILE	*sndfile ;

	unlink (fifoname) ;
	exit_if_true (mkfifo (fifoname, 0600) != 0, "\n\nLine %d : mkfifo ('%s') failed.\n\n", __LINE__, fifoname) ;

	file = fopen (filename, "rb") ;
	exit_if_true (file == NULL, "\n\nLine %d : fopen ('%s') failed.\n\n", __LINE__, filename) ;
	len = fread (buf, 1, sizeof (buf), file) ;
	fclose (file) ;
	exit_if_true (len == 0 || len >= sizeof (buf), "\n\nLine %d : bad source length %zd for '%s'.\n\n", __LINE__, (ssize_t) len, filename) ;

	pid = fork () ;
	exit_if_true (pid < 0, "\n\nLine %d : fork () failed.\n\n", __LINE__) ;

	if (pid == 0)
	{	signal (SIGPIPE, SIG_IGN) ;
		fd = open (fifoname, O_WRONLY) ;
		if (fd < 0)
			_exit (1) ;
		for (offset = 0 ; offset < len ; )
		{	ssize_t written = write (fd, buf + offset, len - offset) ;

			if (written <= 0)
				break ;
			offset += (size_t) written ;
			} ;
		close (fd) ;
		_exit (0) ;
		} ;

	set_sfinfo (sfinfo, format) ;
	sndfile = sf_open (fifoname, SFM_READ, sfinfo) ;

	waitpid (pid, &status, 0) ;
	unlink (fifoname) ;

	return sndfile ;
} /* open_through_fifo */

static void
pipe_frames_test (const PIPE_CASE *testcase)
{	char		filename [256], fifoname [256] ;
	SF_INFO		sfinfo ;
	SNDFILE		*sndfile ;
	sf_count_t	frames ;

	snprintf (filename, sizeof (filename), "pipe_frames.%s", testcase->name) ;
	snprintf (fifoname, sizeof (fifoname), "pipe_frames_fifo.%s", testcase->name) ;

	print_test_name (__func__, testcase->name) ;

	write_source_file (filename, testcase->format) ;
	check_regular_file (filename, testcase->format) ;

	sndfile = open_through_fifo (filename, fifoname, testcase->format, &sfinfo) ;
	exit_if_true (sndfile == NULL, "\n\nLine %d : sf_open ('%s') failed : %s\n\n", __LINE__, fifoname, sf_strerror (NULL)) ;

	frames = sfinfo.frames ;
	sf_close (sndfile) ;
	unlink (filename) ;

	exit_if_true (frames < 0, "\n\nLine %d : negative frame count %" PRId64 " for '%s'.\n\n", __LINE__, frames, testcase->name) ;

	exit_if_true (frames != SF_COUNT_MAX && frames != FRAME_COUNT,
			"\n\nLine %d : pipe frame count %" PRId64 " for '%s' is neither SF_COUNT_MAX nor %d.\n\n",
			__LINE__, frames, testcase->name, FRAME_COUNT) ;

	puts ("ok") ;
} /* pipe_frames_test */

int
main (void)
{	static const PIPE_CASE cases [] =
	{	{ "ircam", SF_FORMAT_IRCAM | SF_FORMAT_PCM_16 },
		{ "nist", SF_FORMAT_NIST | SF_FORMAT_PCM_16 },
		{ "paf", SF_FORMAT_PAF | SF_FORMAT_PCM_16 },
		{ "w64", SF_FORMAT_W64 | SF_FORMAT_PCM_16 },
		/* VOX ADPCM has no container, so the format has to be declared
		** by the caller for the read side as well.
		*/
		{ "vox", SF_FORMAT_RAW | SF_FORMAT_VOX_ADPCM },
		} ;
	int k ;

	fill_buffer () ;

	for (k = 0 ; k < ARRAY_LEN (cases) ; k++)
		pipe_frames_test (cases + k) ;

	return 0 ;
} /* main */

#else

int
main (void)
{	printf ("\n   This test needs a POSIX pipe, skipping.\n\n") ;
	return 0 ;
} /* main */

#endif
