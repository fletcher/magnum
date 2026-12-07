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

#if defined(_WIN32) || defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER)
	#include <windows.h>
#endif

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


static int magnum_main(int argc, char * const argv[]) {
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
		text_buffer * json_text = NULL;
		JSON_Value * j = NULL;

		// Buffer output
		text_buffer * out = text_buffer_new(0);

		if (out == NULL) {
			fprintf(stderr, "Cannot allocate buffer.\n");
			return EXIT_FAILURE;
		}

		// Parse for current directory path
		char * dir, * file, * absolute;

		switch (argc - optind) {
			default:
				if (strcmp("-", argv[optind])) {
					json_text = buffer_filename(argv[optind], 0);

					if (json_text == NULL) {
						fprintf(stderr, "Cannot read JSON file '%s'\n", argv[optind]);
						err = EXIT_FAILURE;
						goto cleanup;
					}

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


#if defined(_WIN32) || defined(__WIN32) || defined(__WIN32__) || defined(_MSC_VER)
int wmain(int argc, wchar_t * argv[]) {
	char ** utf8 = calloc((size_t) argc + 1, sizeof * utf8);

	if (utf8 == NULL) {
		return EXIT_FAILURE;
	}

	int status = EXIT_FAILURE;
	int i = 0;

	for (; i < argc; i++) {
		int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
										argv[i], -1, NULL, 0, NULL, NULL);

		if (bytes <= 0) {
			break;
		}

		utf8[i] = malloc((size_t) bytes);

		if (utf8[i] == NULL ||
				WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
									argv[i], -1, utf8[i], bytes, NULL, NULL) == 0) {
			break;
		}
	}

	if (i == argc) {
		status = magnum_main(argc, utf8);
	} else {
		fprintf(stderr, "Cannot convert command-line arguments to UTF-8\n");
	}

	for (int j = 0; j < argc; j++) {
		free(utf8[j]);
	}

	free(utf8);
	return status;
}
#else
int main(int argc, char * argv[]) {
	return magnum_main(argc, argv);
}
#endif
