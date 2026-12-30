# JsonLib - 1.2.1 - 2026-12-31

## Changed

- A key that is not in quotes now only accepts the escapes that JSON5 allows in one. That
  is `\uXXXX`, and only for a character that could be in the key without being escaped.
  Any escape used to be accepted in the same way as in a string, so `{a\nb:1}` gave a key
  with a new line in it, and `{a\u0020b:1}` one with a space. These are now errors. An
  escaped character outside of ASCII is still accepted without checking that it is a
  letter, unless it is half of a surrogate pair.

## Fixed

- A `//` comment only ended at a line feed. JSON5 also ends one at a carriage return, a
  line separator (U+2028), or a paragraph separator (U+2029), and after one of those the
  comment carried on to the next line feed. The JSON in between was left out with no
  error, so `[1, // one\r2,\n3]` was read as `[1,3]`. If there was no line feed then it
  carried on to the end, which gave `JL_STATUS_END_OF_DATA` if any of the JSON was still
  to come. Found by `@xzsxhcs`. (#3)
- A key that is not in quotes could not start with an escaped character. `{\u0041:1}` was
  rejected, although an escaped character was accepted anywhere else in the key. Found by
  `@xzsxhcs`. (#3)
- JSON that ended straight after a key that is not in quotes gave
  `JL_STATUS_INVALID_DATA`. It now gives `JL_STATUS_END_OF_DATA`, the same as when the key
  is in quotes.

# JsonLib - 1.2.0 - 2026-12-15

## Added

- The names of a group, or of a group and a test, can be given to the unit tests on the
  command line to only run those. `--help` lists them. `WjTestLib` was documented as
  having this but all options were ignored.

## Changed

- Anything other than white space (or comments in JSON5) after the end of the JSON is now
  an error. Text such as `{"a":1} xyz` or `[1],` used to be accepted with the end of it
  ignored, even in strict mode.
- Numbers that are not valid are now rejected rather than being read as something close to
  them. These are ones with no digits in the exponent, where `1e` was read as `1`, and
  ones with extra leading zeros such as `007`. `JlSetObjectNumberString` also now fails if
  there is anything after the number in the string.
- A number that is infinity or NaN now gives `JL_STATUS_INVALID_DATA` when outputting
  JSON, which has no way to represent them. They were being output as `inf` and `nan`,
  which other parsers would reject. If any of the JSON5 output flags are set then they are
  output as `Infinity` and `NaN`.
- An empty string is no longer treated as a `null`. Reading `""` into a `char*` field
  gives a pointer to an empty string, where it used to be NULL. An empty string in a
  struct is output as `""` where it used to be `null`, which includes every `char[n]`
  field that is empty.
- A string containing a UTF-8 character that uses more bytes than it needs is now an error
  when it is output, as that is not valid UTF-8. These were being copied to the output as
  they were, including with `JL_OUTPUT_FLAGS_ASCII` which is meant to only output ASCII.
- Outputting large JSON is much faster. The output buffer now doubles in size when it is
  full rather than growing by 16 KB each time, which needed everything to be copied for
  every 16 KB of output.
- Parsing a dictionary with a large number of keys is much faster. Each key was compared
  with all of the ones before it to check that it was not repeated, so less than 1 MB of
  JSON could take many seconds to parse. Finding and removing items by key is faster as
  well.
- `JlIsObjectNumberHex` now returns a `bool`. It was declared as returning `JL_NUM_TYPE`,
  although the value was always true or false.
- Parsing strings with a large number of escaped characters (`\uXXXX`) is much faster.
  Each one took longer the more JSON there was after it.
- `\'` in a string or key is now an error in strict mode, as JSON does not allow a single
  quote to be escaped. It is still accepted when parsing JSON5.

## Fixed

- A single value given for an array field was accepted if it was the same type as the
  array's elements, and was written over the pointer to the array. This let the JSON
  choose an address that was then freed, and a dictionary given for an array of structs
  could write past the end of the struct. It now returns `JL_STATUS_WRONG_TYPE`. A `null`
  given for an array of strings was also accepted, and is now rejected in the same way.
  (#1)
- Output with `JL_OUTPUT_FLAGS_ASCII` overran a stack buffer by two bytes for the
  character U+FFFF, and escaped every character above it incorrectly because the surrogate
  pairs were missing their 0xD800 and 0xDC00 bases. For example U+1F600 was output as
  `\u003d\u0200` and is now `\ud83d\ude00`. (#2)
- Strings and keys containing non ASCII characters that were not escaped were rejected as
  invalid on platforms where `char` is signed (including x86 and Apple). This meant the
  library could not read back its own default output.
- Dictionary keys were output without being escaped. A key with a quote, backslash, or
  control character in it gave invalid JSON, and one crafted to do so could add extra
  items to the dictionary. Keys are now escaped in the same way as strings, including for
  `JL_OUTPUT_FLAGS_ASCII`.
- An empty string was rejected as a dictionary key, although `{"":1}` is valid JSON.
- Memory leak when parsing a dictionary with a repeated key. The value of the second one,
  and everything within it, was not freed.
- A value that started with `n` but was not `null` could be accepted as a string. For
  example `[nul"]` was parsed as `["ul"]`.
- Numbers were read and written with the decimal point of the current locale. In an
  application that set one where it is a comma, such as German, `1.5` was read as `1`, and
  was written as `1,5` which is not valid JSON.
- Parsing JSON5 now accepts every form of number that it allows. `Infinity`, hex numbers
  with a sign (`-0x10`), and an exponent straight after the decimal point (`1.e5`) were
  all rejected. `NaN`, and the short form `inf`, were only accepted if they were the last
  thing in the JSON, so could not be used in a list or dictionary.
- Infinity and NaN could be unmarshalled into a `double` but not a `float`.
- `JlGetObjectNumberU64` failed with `JL_STATUS_VALUE_OUT_OF_RANGE` for a positive number
  if it had been set as a signed one.
- `-0` could not be unmarshalled into an integer.
- Parsing JSON5 strings now accepts everything that it allows in one. It rejected `\xHH`,
  `\v`, and `\0`, any other character being escaped, control characters such as a tab, and
  new lines being escaped in a key.
- Decoding Base64 that contains no data reported that it was out of memory if the memory
  allocator returns NULL for an allocation of 0 bytes. No allocation is made for this now.
- A `JlMarshallBinary` field was output as `null` if its size was the first field in the
  struct.
- Memory leaks when marshalling a struct failed. The objects for a list, or a struct
  within a list, were not freed if something in them could not be marshalled, such as a
  fixed size string that was not terminated.
- When unmarshalling failed with `IgnoreExistingValuesInStruct` set, every pointer in the
  struct was freed. That option is for structs where these may not have come from this
  library, so it could crash or corrupt memory. Only what was allocated by the failed call
  is freed now.
- Memory leak when unmarshalling failed part way through a struct in an array.
- Unmarshalling a `null` with `IgnoreExistingValuesInStruct` set left the old pointer in
  the struct rather than setting it to NULL.
- Marshalling a fixed size array read past the end of it if its count field was larger
  than the array. This now returns `JL_STATUS_TOO_MANY_ITEMS`, the same as when
  unmarshalling more items than will fit.
- The error position was always 0 when unmarshalling JSON that does not have a dictionary
  as its root.
- JSON that was nested 63 or 64 levels deep could be parsed but not output. The limit for
  both is now `MAX_JSON_DEPTH` (64).
- `JsonRewrite` and `JsonLibSample` could not read files of 2 GB or more. Some sizes
  failed, and others only read part of the file with no error. They now read files of any
  size, and `JsonRewrite` can read from a pipe such as `/dev/stdin`.
- `JsonLibSample` replaced an existing file with a new one if it could not read it. It now
  only creates a new file when there isn't one there.
- `JsonRewrite` did not accept the same option being used twice in a row.
- `JsonRewrite` and `JsonLibSample` did not report an error if the output could not be
  written, for example because the disk was full.
- `JsonLibSample` used a NULL pointer as a string if there was no name in the file, and
  did not free the memory that it read the file into.
- `JsonLib.h` did not include `stdlib.h`, which the default `JlAlloc` and `JlFree` need.
  Using either of them in a file that did not include it itself gave a compile error.
- `JL_VERSION` and `JL_VERSION_STR` were still set to 1.0.0 in the 1.1.0 release.
- Several errors in the documentation. The function for parsing strict JSON was given a
  name that does not exist (it is `JlJsonToStructEx`), trailing commas were said to only
  be used when indenting, and `JL_OUTPUT_FLAGS_ASCII` was missing from the list of flags.
  It also said that everything in JSON5 is accepted, and now lists what is not.

## Removed

- `Include/WjTestLib_Memory.c` from `WjTestLib`, an unfinished early copy of
  `Source/WjTestLib.c`. It was not part of the build.

# JsonLib - 1.1.0 - 2026-07-12

## Added

- `Makefile` wrapping the CMake build. `make build` compiles everything, `make test` runs
  the unit tests, and `make help` (the default target) lists the rest.
- Regression tests for the fixes below to parsing, output, and the range of floats
  (`ZeroAndNegativeFloats`, `SurrogatePairs`, and `LargeKeyAndDeepNesting`).
- `ctest` integration. The test executable is registered with `add_test`, and `make ctest`
  runs it portably.
- Documentation built with `wj-mkdocs`. `make docs` produces a self-contained HTML site in
  `html/`, and `make publish-docs` publishes it to the WaterJuice docs site via
  `wj-publish`.

## Fixed

- Heap buffer overflow when writing a dictionary key larger than the output buffer's grow
  block (16 KB). The buffer now grows by whole blocks until the data fits.
- Test harness (WjTestLib) always exited with a success code even when tests failed,
  because the per-test result was discarded in the run loop. A failing assert now produces
  a non-zero exit code, so `make test`, `make ctest`, and CI can actually gate on it. A
  memory leak in a test now also fails the run, matching how the printed summary already
  reported it.
- Test helper `FloatsAreEqual` divided by the expected value, giving a divide-by-zero
  (NaN, wrongly reported as unequal) when comparing against zero. It now compares relative
  to the larger magnitude.
- Missing nesting-depth bound on the output side: serializing an object tree nested deeper
  than `MAX_JSON_DEPTH` overran the fixed process stack. It now returns
  `JL_STATUS_JSON_NESTING_TOO_DEEP`, matching the parser.
- Unmarshalling a number into a `float` field rejected zero, negatives, and subnormals
  because the lower bound was `FLT_MIN` (smallest positive normal) instead of `-FLT_MAX`.
- Zero-valued float literals (`0.0`, `-0.0`) were rejected as invalid data during parsing.
- Surrogate-pair decoding validated the wrong half, accepting an invalid low surrogate (>=
  0xE000) instead of rejecting it.
- Unchecked size multiplication when allocating an unmarshalled array could overflow
  `size_t` on 32-bit platforms; oversized lists now return `JL_STATUS_TOO_MANY_ITEMS`.

## Removed

- `Source/DataModel.c`, a stale pre-rename copy of `JlDataModel.c`. It was not part of the
  build and could not compile, as the headers it included no longer exist.

# JsonLib - 1.0.0 - 2019-11-24

Initial release.

## Added

- Marshalling of C structures to JSON, and unmarshalling of JSON back into C structures,
  driven by a declarative `JlMarshallElement` mapping table built with the `JlMarshall*`
  macros.
- Parsing of both JSON5 and strict JSON. JSON5 is accepted by default; strict mode is
  available via the `Ex` functions.
- Output of both JSON and JSON5, with flags for indenting, ASCII escaping, bare keywords,
  single quotes, trailing commas, and hex numbers.
- Supported field mappings: strings, structs, unsigned and signed integers (8/16/32/64
  bit), hex formatted unsigned integers, floats and doubles, bools, and Base64 encoded
  binary blobs. Each is available as a single value, an allocated array, and a fixed size
  array, except for the binary blobs. Those are only available as a single value, which
  can either be in an allocated buffer or one that is a fixed size.
- `JsonLibTests` unit test suite, built on the bundled `WjTestLib` test framework with
  allocation tracking for leak detection.
- `JsonRewrite` command line tool for reading a JSON file and writing it back out in a
  chosen format.
- `JsonLibSample` minimal example program.
