/**

	Magnum -- C implementation of Mustache logic-less templates

	@file spec_magnum.c

	Tests specific to magnum, as opposed to the general Mustache spec.


	@brief Bootstrap test suite from https://github.com/mustache/spec


	@author	Fletcher T. Penney
	@bug


**/

/*

	Original Code Copyright © 2017-2018 Fletcher T. Penney.

	## The MIT License ##

	Permission is hereby granted, free of charge, to any person obtaining a copy
	of this software and associated documentation files (the "Software"), to deal
	in the Software without restriction, including without limitation the rights
	to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
	copies of the Software, and to permit persons to whom the Software is
	furnished to do so, subject to the following conditions:

	The above copyright notice and this permission notice shall be included in
	all copies or substantial portions of the Software.

	THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
	IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
	FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
	AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
	LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
	OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
	THE SOFTWARE.

*/


#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "text_buffer.h"
#include "libMagnum.h"


#ifdef TEST
#include "CuTest.h"

static void text_buffer_append_text_helper(text_buffer * b, const char * text) {
	text_buffer_append_text(b, text, strlen(text));
}

void Test_magnum_spec_magnum(CuTest * tc) {
	text_buffer * source = text_buffer_new(0);
	text_buffer * out = text_buffer_new(0);

	// Determine current directory
	char cwd[PATH_MAX];
	getcwd(cwd, sizeof(cwd));

	// Shift to ../test/partials
	strcat(cwd, "/../test/partials");

	// Literal JSON
	// '$' indicates that the template should should be replaced with the raw JSON.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{$person}}");
	magnum_populate_from_string(source, "{\"person\":{\"name\":\"John Doe\",\"age\":35,\"title\":\"King of the World\"}}", out, cwd);
	CuAssertStrEquals(tc, "{\\\"name\\\":\\\"John Doe\\\",\\\"age\\\":35,\\\"title\\\":\\\"King of the World\\\"}", out->text);

	// Escaped tag names
	// ':' indicates that the rest of the tag name should be used literally.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{:>text}}");
	magnum_populate_from_string(source, "{\">text\":\"templated text\"}", out, cwd);
	CuAssertStrEquals(tc, "templated text", out->text);

	// A delimiter directive must contain exactly two tokens.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{= <% %> EXTRA =}}");
	CuAssertIntEquals(tc, -1, magnum_populate_from_string(source, "{}", out, cwd));

	// Consume the directive's old closer before using the new pair.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{= <% LONGER =}}<%nameLONGER");
	CuAssertIntEquals(tc, 0, magnum_populate_from_string(source, "{\"name\":\"Magnum\"}", out, cwd));
	CuAssertStrEquals(tc, "Magnum", out->text);

	// Trim trailing whitespace from a padded 256-byte key.
	char long_key[257];
	char template_text[sizeof long_key + 6];
	char json[sizeof long_key + 10];
	memset(long_key, 'a', sizeof long_key - 1);
	long_key[sizeof long_key - 1] = '\0';
	snprintf(template_text, sizeof template_text, "{{ %s }}", long_key);
	snprintf(json, sizeof json, "{\"%s\":\"yes\"}", long_key);

	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, template_text);
	CuAssertIntEquals(tc, 0, magnum_populate_from_string(source, json, out, cwd));
	CuAssertStrEquals(tc, "yes", out->text);

	text_buffer_free(source, 1);
	text_buffer_free(out, 1);
}
#endif

