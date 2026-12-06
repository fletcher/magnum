/**

	libMagnum -- C implementation of Mustache logic-less templates

	@file main.c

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
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "libMagnum.h"

#include "file.h"
#include "parson.h"
#include "text_buffer.h"

#ifdef TEST
	#include "CuTest.h"
#endif


#ifdef TEST
// Remove static keyword to enable this test
static void Test_void_function(CuTest * tc) {
	CuAssertIntEquals(tc, 0, 0);
}
#endif


#define F(i,n) for(int i= 0;i<n;i++)



/// Load JSON from string
/// JSON_Value will need to be freed
JSON_Value * json_from_string(const char * string) {
	// Parse JSON source string
	JSON_Value *	root_value;

	root_value = json_parse_string(string);

	if (json_value_get_type(root_value) == JSONError) {
		fprintf(stderr, "Invalid JSON...\n");
		json_value_free(root_value);
		return NULL;
	}

	return root_value;
}


/// Open file for reading regardless of OS
/// NOTE: Disabled Windows variant as this seemed to break parsing files with non-ASCII characters
/// (the opposite of what this is supposed to do...)
FILE * flex_fopen(const char * fname) {
	FILE * in = NULL;

#if (defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER))
	in = fopen(fname, "rb");
	// int wchars_num = MultiByteToWideChar(CP_UTF8, 0, fname, -1, NULL, 0);
	// wchar_t * wstr = malloc(sizeof(wchar_t) * (wchars_num + 1));
	// MultiByteToWideChar(CP_UTF8, 0, fname, -1, wstr, wchars_num);

	// in = _wfopen(wstr, L"rb");

	// free(wstr);
#else
	in = fopen(fname, "r");
#endif

	// if (!in) {
	// 	if (errno == EPERM || errno == EACCES) {
	// 		fprintf(stderr, "No permission to access %s.\n", fname);
	// 	} else {
	// 		fprintf(stderr, "Failed to access %s (%d).\n", fname, errno);
	// 	}
	// }

	return in;
}



int main(int argc, char * const argv[]) {
	int option;
	int err = 0;

	// Set offset to 1 if we want an "action" immediately following the program when called
	// e.g.  ./foo bar -x -y -z
	int offset = 0;

	// if (argc > 1) {
	// 	if (argv[1][0] != '-' || argv[1][1] == '-') {
	// 		// Skip action or long argument (e.g. `--help`)
	// 		offset = 1;
	// 	}
	// }


	// Read short options
	while ((option = getopt(argc - offset, &argv[offset], ":hxy:")) != -1) {
		switch (option) {
			case 'h':
				// help -- display usage
				fprintf(stdout, "%s: option recognized -- %c\n", argv[0], option);
				err = -1;
				break;

			case 'x':
				// option without argument
				fprintf(stdout, "%s: option recognized -- %c\n", argv[0], option);
				break;

			case 'y':
				// option with required argument
				fprintf(stdout, "%s: option recognized -- %c (%s)\n", argv[0], option, optarg);
				break;

			case ':':
				// required argument is missing
				fprintf(stdout, "%s: option needs value -- %c\n", argv[0], optopt);
				err = 1;
				break;

			case '?':
				// option is not recognized
				fprintf(stderr, "%s: option not recognized -- %c\n", argv[0], optopt);
				err = 1;
				break;
		}
	}


	// Is an action required?
	// if (!err && !offset) {
	// 	fprintf(stderr, "%s: action missing\n", argv[0]);
	// 	err = 1;
	// }

	if (err == 0) {
		if (optind >= argc) {
			// Required argument missing
			err = 1;
		} else if ((argc > 1) && strcmp(argv[1], "--help") == 0) {
			// help -- display usage
			err = -1;
		} else {
		}
	}

	if (err) {
		// Error
		fprintf(stderr, "usage: %s [JSON file]? [mustache file(s)]\n", argv[0]);
		fprintf(stderr, "*\tIf only 1 argument is used, the JSON will be read from stdin.\n");
		fprintf(stderr, "*\tEither the JSON filename or mustache filename can be replaced with \"-\" to read that argument from stdin.\n");
	} else {
		// Proceed

		// Store JSON data
		FILE * json_file = NULL;
		text_buffer * json_text = NULL;
		JSON_Value * j = NULL;

		// Buffer output
		text_buffer * out = text_buffer_new(0);

		// Parse for current directory path
		char * dir, * file, * absolute;

		switch (argc - optind) {
			default:
				if (strcmp("-", argv[optind])) {
					if (!(json_file = flex_fopen(argv[optind]))) {
						fprintf(stderr, "Cannot open JSON file '%s'\n", argv[optind]);
						err = EXIT_FAILURE;
						goto cleanup;
					}

					json_text = buffer_file(json_file, 0);
					fclose(json_file);
					optind++;
					break;
				}

				// Use stdin
				optind++;

			case 1:
				json_text = buffer_file(stdin, 0);
				break;
		}

		if (json_text != NULL) {
			j = json_from_string(json_text->text);
		} else {
			fprintf(stderr, "Cannot read JSON input\n");
		}

		if (j == NULL) {
			// Error loading JSON
			err = EXIT_FAILURE;
			goto cleanup;
		}

		while (optind < argc) {
			if (strcmp("-", argv[optind])) {
				absolute = absolute_path_for_argument(argv[optind]);

				if (absolute == NULL) {
					fprintf(stderr, "Cannot resolve template '%s'\n", argv[optind]);
					err = EXIT_FAILURE;
					goto cleanup;
				}

				split_path_file(&dir, &file, absolute);

				text_buffer * template = buffer_filename(argv[optind++], 0);
				int rc = magnum_populate_from_json(template, j, out, dir, NULL);

				text_buffer_free(template, 1);
				free(dir);
				free(file);

				if (rc < 0) {
					fprintf(stderr, "Failed to render template '%s'\n", absolute);
					free(absolute);
					err = EXIT_FAILURE;
					goto cleanup;
				}

				free(absolute);
			} else {
				text_buffer * template = buffer_file(stdin, 0);
				int rc = magnum_populate_from_json(template, j, out, NULL, NULL);
				text_buffer_free(template, 1);
				optind++;

				if (rc < 0) {
					fprintf(stderr, "Failed to render template from stdin\n");
					err = EXIT_FAILURE;
					goto cleanup;
				}
			}
		}

		if (fwrite(out->text, 1, out->len, stdout) != out->len || fflush(stdout) == EOF) {
			fprintf(stderr, "Cannot write rendered output to stdout\n");
			err = EXIT_FAILURE;
		}

cleanup:
		text_buffer_free(json_text, 1);
		json_value_free(j);
		text_buffer_free(out, 1);
	}


	// Clean up

	return err;
}
