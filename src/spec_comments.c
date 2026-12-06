/**

	Magnum -- C implementation of Mustache logic-less templates

	@file spec_comments.c

	Comment tags represent content that should never appear in the resulting
output.

The tag's content may contain any substring (including newlines) EXCEPT the
closing delimiter.

Comment tags SHOULD be treated as standalone when appropriate.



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

static void text_buffer_append_text_helper(text_buffer * b, const char * text) {
	text_buffer_append_text(b, text, strlen(text));
}

#ifdef TEST
#include "CuTest.h"

void Test_magnum_spec_comments(CuTest * tc) {
	text_buffer * source = text_buffer_new(0);
	text_buffer * out = text_buffer_new(0);

	// Determine current directory
	char cwd[PATH_MAX];
	getcwd(cwd, sizeof(cwd));

	// Shift to ../test/partials
	strcat(cwd, "/../test/partials");

	// Inline
	// Comment blocks should be removed from the template.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "12345{{! Comment Block! }}67890");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "1234567890", out->text);

	// Multiline
	// Multiline comments should be permitted.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "12345{{!\n  This is a\n  multi-line comment...\n}}67890\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "1234567890\n", out->text);

	// Standalone
	// All standalone comment lines should be removed.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "Begin.\n{{! Comment Block! }}\nEnd.\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "Begin.\nEnd.\n", out->text);

	// Indented Standalone
	// All standalone comment lines should be removed.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "Begin.\n  {{! Indented Comment Block! }}\nEnd.\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "Begin.\nEnd.\n", out->text);

	// Standalone Line Endings
	// "\r\n" should be considered a newline for standalone tags.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "|\r\n{{! Standalone Comment }}\r\n|");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "|\r\n|", out->text);

	// Standalone Without Previous Line
	// Standalone tags should not require a newline to precede them.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "  {{! I'm Still Standalone }}\n!");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "!", out->text);

	// Standalone Without Newline
	// Standalone tags should not require a newline to follow them.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "!\n  {{! I'm Still Standalone }}");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "!\n", out->text);

	// Multiline Standalone
	// All standalone comment lines should be removed.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "Begin.\n{{!\nSomething's going on here...\n}}\nEnd.\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "Begin.\nEnd.\n", out->text);

	// Indented Multiline Standalone
	// All standalone comment lines should be removed.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "Begin.\n  {{!\n    Something's going on here...\n  }}\nEnd.\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "Begin.\nEnd.\n", out->text);

	// Indented Inline
	// Inline comments should not strip whitespace
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "  12 {{! 34 }}\n");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "  12 \n", out->text);

	// Surrounding Whitespace
	// Comment removal should preserve surrounding whitespace.
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "12345 {{! Comment Block! }} 67890");
	magnum_populate_from_string(source, "{}", out, cwd);
	CuAssertStrEquals(tc, "12345  67890", out->text);

	text_buffer_free(source, 1);
	text_buffer_free(out, 1);
}
#endif

