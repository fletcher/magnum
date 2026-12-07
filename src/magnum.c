/**

	libMagnum -- C implementation of Mustache logic-less templates

	@file magnum.c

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


#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libMagnum.h"

#include "file.h"
#include "parson.h"
#include "text_buffer.h"


#ifdef TEST
	#include "CuTest.h"
#endif


#define kMaxKeyLength			1024
#define kMaxDepth				256
#define kMaxDelimiterLength		16

#if !defined(MAX)
	#define MAX(A,B) ((A) >= (B) ? (A) : (B))
#endif

#if !defined(MIN)
	#define MIN(A,B) ((A) <= (B) ? (A) : (B))
#endif


static int text_buffer_append_text_helper(text_buffer * b, const char * text) {
	return text_buffer_append_text(b, text, strlen(text));
}

/// Track JSON data and pointer to current object
struct closure {
	JSON_Value *	root;			//!< Root data value
	int				depth;			//!< Depth in stack
	int 			partial_depth;	//!< Recursive partials
	text_buffer *	out;			//!< Output destination

	const char 	*	directory;	//!< Initial search directory for partials

	int (*load_partial)(char *, text_buffer *, struct closure *, char **);

	struct {
		JSON_Value *	container;
		JSON_Value *	val;
		int				index;
		int				count;
	} stack[kMaxDepth];
};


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


// Resolve `name` to find the proper value
static JSON_Value * find(struct closure * c, const char * name) {
	if (strcmp(name, ".") == 0) {
		return c->stack[c->depth].val;
	}

	const char * dot = strchr(name, '.');
	char first[kMaxKeyLength + 1];
	const char * lookup = name;

	if (dot != NULL) {
		size_t len = (size_t) (dot - name);

		if (len > kMaxKeyLength) {
			return NULL;
		}

		memcpy(first, name, len);
		first[len] = '\0';
		lookup = first;
	}

	for (int i = c->depth; i >= 0; i--) {
		JSON_Object * object = json_value_get_object(c->stack[i].val);
		JSON_Value * value = json_object_get_value(object, lookup);

		if (value != NULL) {
			return dot == NULL ? value
				   : json_object_dotget_value(json_value_get_object(value), dot + 1);
		}
	}

	return NULL;
}


// Indent each line of partial
static int indent_text(text_buffer * text, const char * indent, size_t indent_len) {
	if (indent_len == 0 || text->len == 0) {
		return 0;
	}

	text_buffer * indented = text_buffer_new(text->len);

	if (indented == NULL) {
		return -1;
	}

	size_t start = 0;

	while (start < text->len) {
		size_t end = start;

		while (end < text->len &&
				text->text[end] != '\r' && text->text[end] != '\n') {
			end++;
		}

		if (end < text->len && text->text[end] == '\r') {
			end++;
		}

		if (end < text->len && text->text[end] == '\n') {
			end++;
		}

		if ((start != 0 && !text_buffer_append_text(indented, indent, indent_len)) ||
				!text_buffer_append_text(indented, text->text + start, end - start)) {
			text_buffer_free(indented, 1);
			return -1;
		}

		start = end;
	}

	text_buffer old = *text;
	*text = *indented;
	*indented = old;
	text_buffer_free(indented, 1);
	return 0;
}


// Load partial
static int load_partial(char * name, text_buffer * partial, struct closure * c, char ** search_directory) {
	// Require search_directory to enable partials
	if (*search_directory == NULL) {
		return -1;
	}

	text_buffer * load;

	// Check for partial from current directory
	char * target = concatenate_paths(*search_directory, name, 1);
	load = target != NULL ? buffer_filename(target, 0) : NULL;

	if ((load == NULL) && (c->directory)) {
		// Check at starting directory
		free(target);

		target = concatenate_paths(c->directory, name, 1);
		load = target != NULL ? buffer_filename(target, 0) : NULL;
	}

	if (load == NULL) {
		free(target);
		return -1;
	}

	// Adjust search_directory
	free(*search_directory);
	split_path_file(search_directory, NULL, target);
	free(target);

	// Copy contents to partial text_buffer
	free(partial->text);
	partial->text = load->text;
	partial->len = load->len;

	text_buffer_free(load, 0);

	return 0;
}


// Print raw JSON
static int print_raw(const char * name, struct closure * closure) {
	JSON_Value * v = find(closure, name);

	if (v == NULL) {
		return 0;
	}

	char * string = json_serialize_to_string(v);

	if (string == NULL) {
		return -1;
	}

	char * c = string;

	if (*c == '"') {
		c++;

		string[strlen(string) - 1] = '\0';
	}

	int appended = 1;

	while (*c && appended) {
		switch (*c) {
			case '\"':
				appended = text_buffer_append_text(closure->out, "\\\"", 2);
				break;

			case '\\':
				c++;

				if (*c != '/' && !text_buffer_append_c(closure->out, '\\')) {
					appended = 0;
					break;
				}

			default:
				appended = text_buffer_append_c(closure->out, *c);
				break;
		}

		if (*c) {
			c++;
		}
	}

	free(string);

	return appended ? 0 : -1;
}


// Formatting routines from https://stackoverflow.com/questions/277772/avoid-trailing-zeroes-in-printf

void morphNumericString (char * s, int n) {
	char * p;
	int count;

	p = strchr (s, '.');			// Find decimal point, if any.

	if (p != NULL) {
		count = n;					// Adjust for more or less decimals.

		while (count >= 0) {		// Maximum decimals allowed.
			count--;

			if (*p == '\0') {		// If there's less than desired.
				break;
			}

			p++;					// Next character.
		}

		*p-- = '\0';				// Truncate string.

		while (*p == '0') {			// Remove trailing zeros.
			*p-- = '\0';
		}

		if (*p == '.') {			// If all decimals were zeros, remove ".".
			*p = '\0';
		}
	}
}


// Deprecated?
/// Round to this many decimal places
void nDecimals (char * s, double d, int n, int buffer_len) {
	int sz;
	double d2;

	// Allow for negative.

	d2 = (d >= 0) ? d : -d;
	sz = (d >= 0) ? 0 : 1;

	// Add one for each whole digit (0.xx special case).

	if (d2 < 1) {
		sz++;
	}

	while (d2 >= 1) {
		d2 /= 10.0;
		sz++;
	}

	// Adjust for decimal point and fractionals.

	sz += 1 + n;

	// Create format string then use it.

	snprintf (s, buffer_len, "%*.*f", sz, n, d);
}


/// Clean up double numbers for printing -- should be reasonable for "normal" numbers,
/// but obviously some scientific uses may have difficulty
static int print_double(text_buffer * out, double value) {
	int precision = value > 1.0 ? 6 : 15;

	int length = snprintf(NULL, 0, "%.*f", precision, value);

	if (length < 0) {
		return -1;
	}

	char * buf = malloc((size_t) length + 1);

	if (buf == NULL) {
		return -1;
	}

	if (snprintf(buf, (size_t) length + 1, "%.*f", precision, value) != length) {
		free(buf);
		return -1;
	}

	// Clean up
	morphNumericString(buf, precision);

	// Append it
	int appended = text_buffer_append_text_helper(out, buf);
	free(buf);
	return appended ? 0 : -1;
}


#ifdef TEST
void Test_print_double(CuTest * tc) {
	text_buffer * out = text_buffer_new(0);
	double d = 1234567890123456;

	print_double(out, d);
	CuAssertStrEquals(tc, "1234567890123456", out->text);
	text_buffer_delete_range(out, 0, -1);

	d = 3.1415926535897932384626433832795028841971693993751058209749445923;
	print_double(out, d);
	CuAssertStrEquals(tc, "3.141593", out->text);
	text_buffer_delete_range(out, 0, -1);


	d = 0.000004999000004999;
	print_double(out, d);
	CuAssertStrEquals(tc, "0.000004999000005", out->text);
	text_buffer_delete_range(out, 0, -1);

	d = 0.000004999000000000;
	print_double(out, d);
	CuAssertStrEquals(tc, "0.000004999", out->text);
	text_buffer_delete_range(out, 0, -1);

	text_buffer_free(out, 1);
}
#endif


/// Replace designated range in source with value of `name`
static int print(const char * name, struct closure * c, int escape) {
	JSON_Value * v = find(c, name);
	const char * s;

	if (v) {
		switch (json_value_get_type(v)) {
			case JSONString:
				s = json_value_get_string(v);

				if (!escape) {
					return text_buffer_append_text(c->out, s, strlen(s)) ? 0 : -1;
				}

				for (; *s != '\0'; s++) {
					const char * entity;

					switch (*s) {
						case '>':
							entity = "&gt;";
							break;

						case '<':
							entity = "&lt;";
							break;

						case '&':
							entity = "&amp;";
							break;

						case '"':
							entity = "&quot;";
							break;

						default:
							entity = NULL;
							break;
					}

					int appended = entity != NULL
								   ? text_buffer_append_text(c->out, entity, strlen(entity))
								   : text_buffer_append_c(c->out, *s);

					if (!appended) {
						return -1;
					}
				}

				return 0;

			case JSONNumber:
				return print_double(c->out, json_value_get_number(v));
				break;

			default:
				break;
		}
	}

	return 0;
}


// Iterate to next instance of array
static int json_next(struct closure * c) {
	if (c->depth <= 0) {
		return -1;
	}

	c->stack[c->depth].index++;

	if (c->stack[c->depth].index >= c->stack[c->depth].count) {
		// Last one
		return 0;
	}

	// Move to next item in array
	JSON_Array * a = json_value_get_array(c->stack[c->depth].container);
	c->stack[c->depth].val = json_array_get_value(a, c->stack[c->depth].index);

	return 1;
}


// Move up one level in the object hierarchy
static int json_leave(struct closure * c) {
	if (c->depth <= 0) {
		return -1;
	}

	c->depth--;

	return 0;
}


static int json_enter(const char * name, struct closure * c) {
	JSON_Value * v = find(c, name);
	JSON_Array * a;

	if (v == NULL) {
		return 0;
	}

	if (c->depth >= kMaxDepth - 1) {
		return -1;
	}

	c->depth++;

	switch (json_value_get_type(v)) {
		case JSONArray:
			a = json_value_get_array(v);
			c->stack[c->depth].count = json_array_get_count(a);

			if (c->stack[c->depth].count == 0) {
				// Nothing to do
				c->depth--;
				return 0;
			}

			c->stack[c->depth].container = v;
			c->stack[c->depth].val = json_array_get_value(a, 0);
			c->stack[c->depth].index = 0;
			break;

		case JSONBoolean:
			if (!json_value_get_boolean(v)) {
				c->depth--;
				return 0;
			}

			c->stack[c->depth].count = 1;
			c->stack[c->depth].container = NULL;
			c->stack[c->depth].val = v;
			c->stack[c->depth].index = 0;
			break;

		case JSONNumber:
			if (!json_value_get_number(v)) {
				c->depth--;
				return 0;
			}

			c->stack[c->depth].count = 1;
			c->stack[c->depth].container = NULL;
			c->stack[c->depth].val = v;
			c->stack[c->depth].index = 0;
			break;

		case JSONString:
		case JSONObject:
			c->stack[c->depth].count = 1;
			c->stack[c->depth].container = NULL;
			c->stack[c->depth].val = v;
			c->stack[c->depth].index = 0;
			break;

		default:
			c->depth--;
			return 0;
	}

	return 1;
}


static int parse(text_buffer * source, const char * opener, const char * closer, struct closure * closure, const char * search_directory) {
	if (source == NULL || memchr(source->text, '\0', source->len) != NULL) {
		return -1;
	}

	if (source-> len >= 2 &&
			(memcmp(source->text, "\xff\xfe", 2) == 0 ||
			 memcmp(source->text, "\xfe\xff", 2) == 0)) {
		return -1;
	}

	text_buffer without_bom;

	if (source->len >= 3 &&
			memcmp(source->text, "\xef\xbb\xbf", 3) == 0) {
		without_bom = *source;
		without_bom.text += 3;
		without_bom.len -= 3;
		source = &without_bom;
	}

	int rc = 0;

	const char * start, * stop, * key;

	// Track breadcrumbs
	struct {
		const char *	key;
		size_t			key_len;
		const char  *	again;
		char			opener[kMaxDelimiterLength + 1];
		char			closer[kMaxDelimiterLength + 1];
		int 			entered;
		int				visible;
	} stack[kMaxDepth];

	int depth = 0;
	int visible = 1;

	char c;

	char op[kMaxDelimiterLength + 1] = {0};
	char cl[kMaxDelimiterLength + 1] = {0};

	memcpy(op, opener, MIN(kMaxDelimiterLength, strlen(opener)));
	memcpy(cl, closer, MIN(kMaxDelimiterLength, strlen(closer)));

	size_t open_len = strlen(op);
	size_t close_len = strlen(cl);

	char key_name[kMaxKeyLength + 1];
	size_t key_len;

	size_t l;

	text_buffer * partial;
	char * dir;
	const char * indent;
	size_t indent_len;

	int standalone;

	// Find first tag
	start = strstr(source->text, op);
	stop = source->text;

	while (start) {
		size_t literal_len = (size_t) (start - stop);
		size_t consumed_close_len = close_len;

		// Copy anything before tag
		if (visible && !text_buffer_append_text(closure->out, stop, start - stop)) {
			return -1;
		}

		size_t prefix_end = closure->out->len;
		int copied_literal = visible;

		// Find end of tag
		stop = strstr(start + open_len, cl);

		if (stop == NULL) {
			// No end to this possible tag
			return -1;
		}

		// Is this a "standalone" tag? (e.g. on a line by itself)
		standalone = 0;
		key = start;

		while ((key > source->text) &&
				((*(key - 1) == ' ') || (*(key - 1) == '\t'))) {
			key--;
		}

		size_t standalone_indent = MIN(literal_len, (size_t) (start - key));

		if ((key == source->text) ||
				((*(key - 1) == '\n') || (*(key - 1) == '\r'))) {
			// Check after tag
			key = stop + close_len;

			while ((*key == ' ') || (*key == '\t')) {
				key++;
			}

			if ((*key == '\n') || (*key == '\r') || (*key == '\0')) {
				standalone = 1;
			}
		}

		// Get key from contents of tag
		key = start + open_len;
		key_len = stop - key;

		c = *key;

		// What sort of key is it?
		switch (c) {
			case '!':
			case '=':
				break;

			case '{':

				// Ensure proper {{{foo}}} config
				for (l = 0; cl[l] == '}'; l++);

				if (cl[l]) {
					if (!key_len || key[key_len - 1] != '}') {
						return -1;
					}

					key_len--;
				} else {
					if (stop[l] != '}') {
						return -1;
					}

					stop++;
				}

				c = '&';

			case '#':
			case '/':
			case '&':
			case '^':
			case '>':
			case ':':	// Indicate that rest of name should be used verbatim -- implemented in <https://gitlab.com/jobol/mustach>
			case '$':
				// Remove leading character from key name
				key++;
				key_len--;

			default:

				// Get text of key
				// Trim whitespace
				while (key_len && isspace((unsigned char) key[0])) {
					key++;
					key_len--;
				}

				while (key_len && isspace((unsigned char) key[key_len - 1])) {
					key_len--;
				}

				if (key_len > kMaxKeyLength) {
					return -1;
				}

				memcpy(key_name, key, key_len);
				key_name[key_len] = '\0';

				break;
		}

		// Do something with this key
		switch (c) {
			case '!':
				// Comment

				break;

			case '=': {
				// Set Delimiter
				if (key_len < 5 || key[key_len - 1] != '=') {
					return -1;
				}

				key++;
				key_len -= 2;

				for (l = 0; l < key_len && isspace((unsigned char) key[l]); l++);

				key += l;
				key_len -= l;

				for (l = 0; l < key_len && !isspace((unsigned char) key[l]); l++);

				if (l == key_len) {
					return -1;
				}

				size_t new_open_len = l;

				while (l < key_len && isspace((unsigned char) key[l])) {
					l++;
				}

				size_t end = l;

				while (end < key_len && !isspace((unsigned char) key[end])) {
					end++;
				}

				size_t new_close_len = end - l;

				while (end < key_len && isspace((unsigned char) key[end])) {
					end++;
				}

				if (new_open_len > kMaxDelimiterLength || new_close_len == 0 ||
						new_close_len > kMaxDelimiterLength || end != key_len ||
						memchr(key, '=', new_open_len) != NULL ||
						memchr(key + l, '=', new_close_len) != NULL) {
					return -1;
				}

				memcpy(op, key, new_open_len);
				op[new_open_len] = '\0';
				memcpy(cl, key + l, new_close_len);
				cl[new_close_len] = '\0';
				open_len = new_open_len;
				close_len = new_close_len;
				break;
			}

			case '^':
			case '#':

				// Begin section
				if (depth == kMaxDepth) {
					return -1;
				}

				rc = visible;

				if (visible && (rc = json_enter(key_name, closure)) < 0) {
					// Error
					return rc;
				}

				// Leave breadcrumbs so we can return
				stack[depth].key = key;
				stack[depth].key_len = key_len;
				stack[depth].again = stop + close_len;

				if (standalone) {
					stack[depth].again += strspn(stack[depth].again, " \t");

					if (*stack[depth].again == '\r') {
						stack[depth].again++;
					}

					if (*stack[depth].again == '\n') {
						stack[depth].again++;
					}
				}

				strcpy(stack[depth].opener, op);
				strcpy(stack[depth].closer, cl);
				stack[depth].entered = rc;
				stack[depth].visible = visible;

				if ((c == '#') == (rc == 0)) {
					visible = 0;
				}

				depth++;

				break;

			case '/':

				// End section
				if ((depth-- == 0) ||
						(key_len != stack[depth].key_len) ||
						(memcmp(stack[depth].key, key, key_len))) {
					// Doesn't match breadcrumb
					return -1;
				}

				rc = visible && (stack[depth].entered ? json_next(closure) : 0);

				if (rc < 0) {
					return rc;
				}

				if (rc) {
					if (standalone && standalone_indent != 0) {
						text_buffer_delete_range(closure->out, closure->out->len - standalone_indent, standalone_indent);
					}

					stop = stack[depth].again;
					strcpy(op, stack[depth].opener);
					strcpy(cl, stack[depth].closer);
					open_len = strlen(op);
					close_len = strlen(cl);
					depth++;
					start = strstr(stop, op);
					continue;
				} else {
					visible = stack[depth].visible;

					if (visible && stack[depth].entered) {
						if ((rc = json_leave(closure)) < 0) {

						}
					}
				}

				break;

			case '>':

				//  Partial
				if (visible) {
					partial = text_buffer_new(0);

					if (partial == NULL) {
						return -1;
					}

					dir = my_strdup(search_directory);

					if (search_directory != NULL && dir == NULL) {
						text_buffer_free(partial, 1);
						return -1;
					}

					rc = (*(closure->load_partial))(key_name, partial, closure, &dir);

					if (standalone) {
						// Determine leading whitespace
						indent = start;
						indent_len = 0;

						while ((indent > source->text) &&
								((*(indent - 1) == ' ') || (*(indent - 1) == '\t'))) {
							indent--;
							indent_len++;
						}

						if (indent_text(partial, indent, indent_len) < 0) {
							free(dir);
							text_buffer_free(partial, 1);
							return -1;
						}
					}

					if (rc == 0) {
						int saved_depth = closure->depth;
						int result = -1;

						if (closure->partial_depth < 32) {
							closure->partial_depth++;
							result = parse(partial, "{{", "}}", closure, dir);
							closure->partial_depth--;
						}

						closure->depth = saved_depth;

						if (result < 0) {
							free(dir);
							text_buffer_free(partial, 1);
							return result;
						}

						rc = 0;
					} else if (rc == -2) {
						// If rc == -2, don't parse the partial, but just insert the resulting text
						if (!text_buffer_append_text(closure->out, partial->text, partial->len)) {
							free(dir);
							text_buffer_free(partial, 1);
							return -1;
						}
					}

					free(dir);
					text_buffer_free(partial, 1);

					if (rc == -1 || rc == -2) {
						rc = 0;
					}
				}

				break;

			case '$':

				// Get literal JSON
				if (visible && print_raw(key_name, closure) < 0) {
					return -1;
				}

				break;

			default:

				// Basic replacement
				if (visible) {
					rc = print(key_name, closure, c != '&');

					if (rc < 0) {
						return rc;
					}

					standalone = 0;
				}

				break;
		}

		// Find next tag
		stop += consumed_close_len;
		start = strstr(stop, op);


		if (standalone) {
			// Remove only indentation copied from this tag's source line.
			if (copied_literal && standalone_indent != 0 &&
					(c != '>' || closure->out->len == prefix_end)) {
				text_buffer_delete_range(closure->out, prefix_end - standalone_indent, standalone_indent);
			}

			// Trim trailing space
			while ((*stop == ' ') || (*stop == '\t')) {
				stop++;
			}

			if (*stop == '\r') {
				stop++;
			}

			if (*stop == '\n') {
				stop++;
			}
		}
	}

	if (depth != 0) {
		return -1;
	}

	// Copy anything after last tag
	if (visible && stop) {
		size_t offset = (size_t)(stop - source->text);

		if (offset < source->len && !text_buffer_append_text(closure->out, stop, source->len - offset)) {
			return -1;
		}
	}

	return rc;
}


/// Given a source string, populate it using data from a JSON value.
/// The resulting text will be appended to `out`.
int magnum_populate_from_json(text_buffer * source, JSON_Value * json, text_buffer * out, const char * search_directory, int (*load_p)(char *, text_buffer *, struct closure *, char **)) {
	if (out == NULL) {
		return -1;
	}

	int rc;

	struct closure c;

	c.root = json;
	c.depth = 0;
	c.partial_depth = 0;
	c.out = out;
	c.directory = search_directory;
	c.stack[0].container = NULL;
	c.stack[0].val = json;
	c.stack[0].index = 0;
	c.stack[0].count = 1;

	if (load_p) {
		c.load_partial = load_p;
	} else {
		c.load_partial = &load_partial;
	}

	rc = parse(source, "{{", "}}", &c, search_directory);

	if (rc < 0) {
		fprintf(stderr, "Error parsing Mustache templates\n");
	}

	return rc;
}


/// Given a source string, populate it using data from a JSON string.
/// The resulting text will be appended to `out`.
int magnum_populate_from_string(text_buffer * source, const char * string, text_buffer * out, const char * search_directory) {
	JSON_Value * v = json_parse_string(string);

	if (v == NULL) {
		return -1;
	}

	int rc = magnum_populate_from_json(source, v, out, search_directory, NULL);

	json_value_free(v);

	return rc;
}



/// Given a source string, populate it using data from a JSON string, using a custom load_partial routine
/// The resulting text will be appended to `out`.
int magnum_populate_from_string_custom_partial(text_buffer * source, const char * string, text_buffer * out, const char * search_directory, int (*load_p)(char *, text_buffer *, struct closure *, char **)) {
	JSON_Value * v = json_parse_string(string);

	if (v == NULL) {
		return -1;
	}

	int rc = magnum_populate_from_json(source, v, out, search_directory, load_p);

	json_value_free(v);

	return rc;
}


/// Given a source string, populate it using data from a JSON file.
/// The resulting text will be appended to `out`.
int magnum_populate_from_file(text_buffer * source, const char * fname, text_buffer * out, const char * search_directory) {
	JSON_Value * v = json_parse_file(fname);

	if (v == NULL) {
		return -1;
	}

	int rc = magnum_populate_from_json(source, v, out, search_directory, NULL);

	json_value_free(v);

	return rc;
}


/// Simplified method to allow use without any other included files.
/// Useful if you have no other need for parson or d_string
int magnum_populate_char_only(const char * source, const char * string, char ** out, const char * search_directory) {
	if (out == NULL) {
		return -1;
	}

	*out = NULL;

	if (source == NULL) {
		return -1;
	}

	text_buffer input = {
		.text = (char *) source,
		.len = strlen(source)
	};

	text_buffer * rendered = text_buffer_new(0);

	if (rendered == NULL) {
		return -1;
	}

	int rc = magnum_populate_from_string(&input, string, rendered, search_directory);

	if (rc < 0) {
		text_buffer_free(rendered, 1);
		return rc;
	}

	*out = rendered->text;
	text_buffer_free(rendered, 0);
	return rc;
}


#ifdef TEST
void Test_magnum(CuTest * tc) {
	text_buffer * source = text_buffer_new(0);
	text_buffer * out = text_buffer_new(0);

	// Basic flat test
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "A\n\n{{ foo }}\n\n{{bar}}\n\nB\n");
	magnum_populate_from_string(source, "{ \"foo\" : \"one\", \"bar\" : 42 }", out, NULL);
	CuAssertStrEquals(tc, "A\n\none\n\n42\n\nB\n", out->text);


	// Simple array
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{#items}}\n    <li><a href=\"{{url}}\">{{name}}</a></li>\n{{/items}}");
	magnum_populate_from_string(source, "{\n  \"items\": [\n      {\"name\": \"red\", \"first\": true, \"url\": \"#Red\"},\n      {\"name\": \"green\", \"link\": true, \"url\": \"#Green\"},\n      {\"name\": \"blue\", \"link\": true, \"url\": \"#Blue\"}\n  ]\n}",
								out, NULL);
	CuAssertStrEquals(tc, "    <li><a href=\"#Red\">red</a></li>\n    <li><a href=\"#Green\">green</a></li>\n    <li><a href=\"#Blue\">blue</a></li>\n",
					  out->text);

	// Array with value testing
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "<h1>{{header}}</h1>\n{{#bug}}\n{{/bug}}\n\n{{#items}}\n  {{#first}}\n    <li><strong>{{name}}</strong></li>\n  {{/first}}\n  {{#link}}\n    <li><a href=\"{{url}}\">{{name}}</a></li>\n  {{/link}}\n{{/items}}\n\n{{#empty}}\n  <p>The list is empty.</p>\n{{/empty}}\n\n");
	magnum_populate_from_string(source, "{\n  \"header\": \"Colors\",\n  \"items\": [\n      {\"name\": \"red\", \"first\": true, \"url\": \"#Red\"},\n      {\"name\": \"green\", \"link\": true, \"url\": \"#Green\"},\n      {\"name\": \"blue\", \"link\": true, \"url\": \"#Blue\"}\n  ],\n  \"empty\": false\n}\n",
								out, NULL);
	CuAssertStrEquals(tc, "<h1>Colors</h1>\n\n    <li><strong>red</strong></li>\n    <li><a href=\"#Green\">green</a></li>\n    <li><a href=\"#Blue\">blue</a></li>\n\n\n",
					  out->text);

	// Array with value testing
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{#empty}}\n  <p>The list is empty.</p>\n{{/empty}}\n\n");
	magnum_populate_from_string(source, "{\n  \"header\": \"Colors\",\n  \"items\": [\n      {\"name\": \"red\", \"first\": true, \"url\": \"#Red\"},\n      {\"name\": \"green\", \"link\": true, \"url\": \"#Green\"},\n      {\"name\": \"blue\", \"link\": true, \"url\": \"#Blue\"}\n  ],\n  \"empty\": false\n}\n",
								out, NULL);
	CuAssertStrEquals(tc, "\n",
					  out->text);

	// Non-false values
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{#person?}}Hi {{name}}!{{/person?}}");
	magnum_populate_from_string(source, "{\"person?\": { \"name\": \"Jon\" }}", out, NULL);
	CuAssertStrEquals(tc, "Hi Jon!", out->text);

	// Comments
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "Foo{{! This is a comment}}");
	magnum_populate_from_string(source, "{}", out, NULL);
	CuAssertStrEquals(tc, "Foo", out->text);


	// Change delimiter
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "* {{default_tags}}\n{{=<% %>=}}\n* <% erb_style_tags %>\n<%={{ }}=%>\n* {{ default_tags_again }}");
	magnum_populate_from_string(source, "{}", out, NULL);
	CuAssertStrEquals(tc, "* \n* \n* ", out->text);


	// Section for number
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{#value}}The value is {{value}}{{/value}}");
	magnum_populate_from_string(source, "{ \"value\" : 50 }", out, NULL);
	CuAssertStrEquals(tc, "The value is 50", out->text);

	text_buffer_delete_range(out, 0, -1);
	magnum_populate_from_string(source, "{ \"value\" : 0.0 }", out, NULL);
	CuAssertStrEquals(tc, "", out->text);


	// Section for string
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "{{#value}}The value is {{value}}{{/value}}");
	magnum_populate_from_string(source, "{ \"value\" : \"50\" }", out, NULL);
	CuAssertStrEquals(tc, "The value is 50", out->text);

	text_buffer_delete_range(out, 0, -1);
	magnum_populate_from_string(source, "{ \"value\" : \"\" }", out, NULL);
	CuAssertStrEquals(tc, "The value is ", out->text);

	text_buffer_delete_range(out, 0, -1);
	magnum_populate_from_string(source, "{  }", out, NULL);
	CuAssertStrEquals(tc, "", out->text);

	// Empty string
	text_buffer_delete_range(source, 0, -1);
	text_buffer_delete_range(out, 0, -1);
	text_buffer_append_text_helper(source, "foo = \"{{foo}}\"\nbar = \"{{bar}}\"\n");
	magnum_populate_from_string(source, "{ \"foo\": \"\", \"bar\": \"BAR\"}", out, NULL);
	CuAssertStrEquals(tc, "foo = \"\"\nbar = \"BAR\"\n", out->text);


	text_buffer_free(source, 1);
	text_buffer_free(out, 1);


	// Char only
	char * tpl = "A\n\n{{ foo }}\n\n{{bar}}\n\nB\n";
	char * ctx = "{ \"foo\" : \"one\", \"bar\" : 42 }";
	char * char_out;

	magnum_populate_char_only(tpl, ctx, &char_out, NULL);
	CuAssertStrEquals(tc, "A\n\none\n\n42\n\nB\n", char_out);
}
#endif

