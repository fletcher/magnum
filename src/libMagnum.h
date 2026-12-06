/**

	libMagnum -- C implementation of Mustache logic-less templates

	@file libMagnum.h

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


#ifndef LIBMAGNUM_LIBMAGNUM_H
#define LIBMAGNUM_LIBMAGNUM_H


/// From text_buffer.h:
typedef struct text_buffer text_buffer;

// From parson.h
typedef struct json_value_t  JSON_Value;


typedef struct closure closure;

/// Given a source string, populate it using data from a JSON value.
/// The resulting text will be appended to `out`.
/// Pass NULL as `load_p` to use the default load_partial function.
int magnum_populate_from_json(text_buffer * source, JSON_Value * json, text_buffer * out, const char * search_directory, int (*load_p)(char *, text_buffer *, closure *, char **));


/// Given a source string, populate it using data from a JSON string.
/// The resulting text will be appended to `out`.
int magnum_populate_from_string(text_buffer * source, const char * string, text_buffer * out, const char * search_directory);


/// Given a source string, populate it using data from a JSON string, using a custom load_partial routine
/// The resulting text will be appended to `out`.
int magnum_populate_from_string_custom_partial(text_buffer * source, const char * string, text_buffer * out, const char * search_directory, int (*load_p)(char *, text_buffer *, struct closure *, char **));


/// Given a source string, populate it using data from a JSON file.
/// The resulting text will be appended to `out`.
int magnum_populate_from_file(text_buffer * source, const char * fname, text_buffer * out, const char * search_directory);


/// Simplified method to allow use without any other included files.
/// Useful if you have no other need for parson or text_buffer
int magnum_populate_char_only(const char * source, const char * string, char ** out, const char * search_directory);


#endif
