# Functions

All functions return a status code of type `JL_STATUS`. `JL_STATUS_SUCCESS` indicates success; all other
values are errors. They are defined in `JlStatus.h`.

The struct-to-JSON functions require that the root JSON object is a dictionary (to match a struct). They
cannot be used to process a JSON document that has a list as its root object.

## JlJsonToStruct

```c
JL_STATUS
    JlJsonToStruct
    (
        char const*                 JsonString,                     // [in]
        JlMarshallElement const*    StructDescription,              // [in]
        size_t                      StructDescriptionCount,         // [in]
        void*                       Structure,                      // [out]
        size_t*                     pErrorAtPos                     // [out] [OPTIONAL]
    );
```

Parses a JSON5 document in `JsonString` and unmarshals the data into `Structure` using the mapping in
`StructDescription`. Items in the JSON that have no mapping are ignored.

The JSON must have a dictionary as its root object. JSON5 syntax is accepted, apart from a few things listed
in [JSON5 support](#json5-support). If an error occurs in parsing or unmarshalling, an error value is returned and `*pErrorAtPos` is set to the approximate
character position.

This function deallocates any existing values within the struct that are being replaced with new JSON
values (it does not deallocate the entire struct, only the items being replaced). To avoid any
deallocations, use `JlJsonToStructEx`.

If unmarshalling fails, every allocation in the struct is deallocated, including those that were already
there. If parsing fails, the struct is not changed.

Use `JlUnmarshallFreeStructAllocs` to free any allocations made in the structure by this function.

## JlJsonToStructEx

```c
JL_STATUS
    JlJsonToStructEx
    (
        char const*                 JsonString,                     // [in]
        JlMarshallElement const*    StructDescription,              // [in]
        size_t                      StructDescriptionCount,         // [in]
        bool                        IgnoreExistingValuesInStruct,   // [in]
        bool                        AllowJson5,                     // [in]
        void*                       Structure,                      // [in,out]
        size_t*                     pErrorAtPos                     // [out] [OPTIONAL]
    );
```

The extended form of `JlJsonToStruct` with two additional options.

`IgnoreExistingValuesInStruct` specifies whether the structure contains existing data from a previous
unmarshal that should be deallocated, or whether existing values should be ignored. If unmarshalling
fails, everything it allocated in the structure is deallocated and those fields are set to NULL. Existing
values are deallocated as well, unless they are being ignored.

`AllowJson5` specifies whether JSON5 is accepted. If false, strict JSON rules are applied (including no
comments).

## JlStructToJson

```c
JL_STATUS
    JlStructToJson
    (
        void const*                 Structure,                      // [in]
        JlMarshallElement const*    StructDescription,              // [in]
        size_t                      StructDescriptionCount,         // [in]
        bool                        IndentedFormat,                 // [in]
        char**                      pJsonStringBuffer               // [out]
    );
```

Marshals the items in `Structure`, as defined by `StructDescription`, into a JSON string. Items in the
structure not defined in the mapping are ignored.

If `IndentedFormat` is true, indented formatting is applied: each item on its own line, four spaces of
indent per nesting level, and a space after the colon in dictionaries. If false, no extra whitespace is
emitted.

This outputs strict JSON. Use `JlStructToJsonEx` to allow JSON5 output.

JSON has no way to represent a floating point value of infinity or NaN. If the structure contains either,
`JL_STATUS_INVALID_DATA` is returned. `JlStructToJsonEx` can output them as JSON5.

Use `JlFreeJsonStringBuffer` to deallocate the JSON string when finished.

## JlStructToJsonEx

```c
JL_STATUS
    JlStructToJsonEx
    (
        void const*                 Structure,                      // [in]
        JlMarshallElement const*    StructDescription,              // [in]
        size_t                      StructDescriptionCount,         // [in]
        JL_OUTPUT_FLAGS             OutputFlags,                    // [in]
        char**                      pJsonStringBuffer               // [out]
    );
```

The extended form of `JlStructToJson`. `OutputFlags` is a set of bit flags controlling the output; with
no flags set, unformatted JSON is produced. Flags can be combined. Flags with `J5` in their name allow the
output to contain things that require a JSON5 parser to read.

| Flag | Effect |
| --- | --- |
| `JL_OUTPUT_FLAGS_ASCII` | Escape all non-ASCII characters. |
| `JL_OUTPUT_FLAGS_INDENT` | Insert spaces and new lines to make the layout readable. |
| `JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS` | Use bare keywords in dictionaries when possible. |
| `JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES` | Use single quotes instead of double quotes for strings. |
| `JL_OUTPUT_FLAGS_J5_TRAILING_COMMAS` | Place a trailing comma in lists and dictionaries. |
| `JL_OUTPUT_FLAGS_J5_ALLOW_HEX` | Allow hex numbers to be written if they are marked as hex in the mapping. |

If any of the `J5` flags is set, a floating point value of infinity or NaN is output as `Infinity`,
`-Infinity`, or `NaN`. If none is set, `JL_STATUS_INVALID_DATA` is returned if the structure contains one.

`JL_OUTPUT_FLAGS_JSON5` defines a standard set for JSON5 output. `JL_OUTPUT_FLAGS_NONE` defines no flags.

Use `JlFreeJsonStringBuffer` to deallocate the JSON string when finished.

## JlFreeJsonStringBuffer

```c
JL_STATUS
    JlFreeJsonStringBuffer
    (
        char**                  pJsonStringBuffer
    );
```

Frees the JSON string allocated by `JlStructToJson` or `JlStructToJsonEx`.

## JlUnmarshallFreeStructAllocs

```c
JL_STATUS
    JlUnmarshallFreeStructAllocs
    (
        JlMarshallElement const*    StructDescription,
        size_t                      StructDescriptionCount,
        void*                       Structure
    );
```

Frees all the allocations made by `JlJsonToStruct` or `JlJsonToStructEx` in a structure. It does not
deallocate the structure itself (which may be a stack variable).

This uses `JlFree` to deallocate items, so all pointers must be allocated and not pointing to static or
constant data.

## JSON5 support

All JSON5 syntax is accepted except for these:

* A key that is not in quotes can only contain ASCII letters, numbers, `_`, and `$`. Any other letter has to be escaped,
  such as `\u00e9`, or the key put in quotes. It is not checked that an escaped character outside of ASCII is a letter.
* The only Unicode space characters that are accepted are the non-breaking space, the line and paragraph separators, and
  the byte order mark.
* Hex numbers can have up to 16 digits, and other numbers must fit in a `double`.

The names `inf` and `nan` are accepted as well as `Infinity` and `NaN`, in upper or lower case.
