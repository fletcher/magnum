/**

	libMagnum -- C implementation of Mustache logic-less templates

	@file file.c

	@brief


	@author	Fletcher T. Penney
	@bug

**/

/*

	Copyright © 2017-2026 Fletcher T. Penney.


	MIT License

	Permission is hereby granted, free of charge, to any person obtaining a copy
	of this software and associated documentation files (the "Software"), to deal
	in the Software without restriction, including without limitation the rights
	to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
	copies of the Software, and to permit persons to whom the Software is
	furnished to do so, subject to the following conditions:

	The above copyright notice and this permission notice shall be included in all
	copies or substantial portions of the Software.

	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
	IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
	FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
	AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
	LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
	OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
	SOFTWARE.

*/


#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"


#ifdef TEST
	#include "CuTest.h"
#endif

// Windows does not know realpath(), so we need a "windows port"
// Fix by @f8ttyc8t (<https://github.com/f8ttyc8t>)
#if (defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER))
// Let compiler know where to find GetFullPathName()
#include <windows.h>

char * realpath(const char * path, char * resolved_path) {
	DWORD  retval = 0;
	DWORD  dwBufSize = 0; // Just in case MAX_PATH differs from PATH_MAX
	char * buffer = NULL;

	if (resolved_path == NULL) {
		// realpath allocates appropiate bytes if resolved_path is null. This is to mimic realpath behavior
		dwBufSize = MAX_PATH; // Use windows MAX_PATH constant, because we are in Windows context now.
		buffer = (char *)malloc(dwBufSize);

		if (buffer == NULL) {
			return NULL; // some really weird is going on...
		}
	} else {
		dwBufSize = MAX_PATH;  // buffer has been allocated using MAX_PATH earlier
		buffer = resolved_path;
	}

	retval = GetFullPathNameA(path, dwBufSize, buffer, NULL);

	if (retval == 0 || retval >= dwBufSize) {
		if (resolved_path == NULL) {
			free(buffer);
		}

		return NULL;
	}

	return buffer;
}

#endif


/// Windows can use either `\` or `/` as a separator -- thanks to t-beckmann on github
///	for suggesting a fix for this.
static int is_separator(char c) {
#if (defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER))
	return c == '\\' || c == '/';
#else
	return c == '/';
#endif
}


#if (defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER))
	#define separator_char '\\'
#else
	#define separator_char '/'
#endif


char * concatenate_paths(const char * dir, const char * path, int resolve) {
	if (dir == NULL || path == NULL) {
		return NULL;
	}

	int absolute = is_separator(path[0]);

#if defined(__WIN32) || defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER)
	int drive_letter = (path[0] >= 'A' && path[0] <= 'Z') ||
					   (path[0] >= 'a' && path[0] <= 'z');

	absolute = absolute || (drive_letter && path[1] == ':' && is_separator(path[2]));
#endif

	size_t dir_len = absolute ? 0 : strlen(dir);
	size_t path_len = strlen(path);
	int add_separator = dir_len != 0 && !is_separator(dir[dir_len - 1]);

	if (path_len > SIZE_MAX - 2 || dir_len > SIZE_MAX - path_len - 2) {
		return NULL;
	}

	size_t len = dir_len + path_len + add_separator + 1;
	char * temp = malloc(len);

	if (temp == NULL) {
		return NULL;
	}

	memcpy(temp, dir, dir_len);

	if (add_separator) {
		temp[dir_len++] = separator_char;
	}

	memcpy(temp + dir_len, path, path_len + 1);

	if (resolve) {
		char * resolved = realpath(temp, NULL);
		free(temp);
		return resolved;
	}

	return temp;
}


/// strndup not available on all platforms
static char * my_strndup(const char * source, size_t n) {
	if (source == NULL) {
		return NULL;
	}

	size_t len = 0;
	char * result;
	const char * test = source;

	// strlen is too slow if strlen(source) >> n
	for (len = 0; len < n; ++len) {
		if (*test == '\0') {
			break;
		}

		test++;
	}

	result = malloc(len + 1);

	if (result) {
		memcpy(result, source, len);
		result[len] = '\0';
	}

	return result;
}


/// strdup() not available on all platforms
static char * my_strdup(const char * source) {
	if (source == NULL) {
		return NULL;
	}

	char * result = malloc(strlen(source) + 1);

	if (result) {
		strcpy(result, source);
	}

	return result;
}


/// Separate filename and directory from a full path
///
/// See http://stackoverflow.com/questions/1575278/function-to-split-a-filepath-into-path-and-file
void split_path_file(char ** dir, char ** file, const char * path) {
	const char * basename = path;

	for (const char * p = path; *p != '\0'; p++) {
		if (is_separator(*p)) {
			basename = p + 1;
		}
	}

	if (dir) {
		*dir = my_strndup(path, basename - path);
	}

	if (file) {
		*file = my_strdup(basename);
	}
}


// Convert argument to absolute path
char * absolute_path_for_argument(const char * arg) {
	char * result = NULL;
#ifdef PATH_MAX
	// If PATH_MAX defined, use it
	char absolute[PATH_MAX + 1];

	if (realpath(arg, absolute) != NULL) {
		result = my_strdup(absolute);
	}

#else
	// If undefined, then we *should* be able to use a NULL pointer to allocate
	result = realpath(arg, NULL);
#endif

	return result;
}
