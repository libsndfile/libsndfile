/*
** Copyright (C) 2026 Mike McClintock <mikemclintock@proton.me>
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

#include "sfconfig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common.h"
#include "id3.h"

#include "test_main.h"

void
test_id3_genre (void)
{	static const char * const passthrough [] =
	{	"Rock",
		"(256)",
		"(99999999999999999999)",
		"(17",
		"17)",
		"()"
		} ;
	size_t k ;

	print_test_name ("id3_process_v2_genre") ;

	if (id3_process_v2_genre (NULL) != NULL)
	{	printf ("\n\nError : NULL genre should return NULL.\n\n") ;
		exit (1) ;
		} ;

	for (k = 0 ; k < ARRAY_LEN (passthrough) ; k++)
	{	const char *result = id3_process_v2_genre (passthrough [k]) ;

		if (result == NULL || strcmp (result, passthrough [k]) != 0)
		{	printf ("\n\nError : genre \"%s\" should pass through unchanged, got \"%s\".\n\n",
					passthrough [k], result ? result : "(null)") ;
			exit (1) ;
			} ;
		} ;

	puts ("ok") ;
} /* test_id3_genre */
