////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JsonLib
//
//  This module contains the code for parsing JSON text into a JlDataObject tree
//
//  This is free and unencumbered software released into the public domain - November 2019 waterjuice.org
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IMPORTS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include "JlStatus.h"
#include "JlMemory.h"
#include "JlBuffer.h"
#include "JlDataModel.h"
#include "JlUnicode.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TYPES
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef enum
{
    DICT_SCAN_STATE_NONE = 0,
    DICT_SCAN_STATE_NEED_KEY = 1,
    DICT_SCAN_STATE_NEED_COLON = 2,
    DICT_SCAN_STATE_NEED_VALUE = 3,
    DICT_SCAN_STATE_NEED_COMMA_OR_END = 4,
} DICT_SCAN_STATE;

typedef struct
{
    JL_DATA_TYPE    Type;
    JlDataObject*   Object;
    bool            FinishedProcessing;
    bool            ProcessedFirstItem;
    bool            ScanForSubObjects;
    bool            PrevScanComma;
    DICT_SCAN_STATE DictionaryScanState;
    char*           CurrentKeyName;
    size_t          CurrentKeyStringIndex;
} ParseStack;

typedef struct
{
    ParseStack*     Stack;
    int32_t         StackIndex;
    char const*     JsonString;
    size_t          JsonStringLength;
    size_t          StringIndex;
    bool            IsJson5;

} ParseParameters;

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PRIVATE FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  LineTerminatorLength
//
//  Returns the number of bytes in the line terminator that String starts with, or 0 if it does not start with one.
//  These are the characters that end a line in json5: line feed, carriage return, line separator (U+2028), and
//  paragraph separator (U+2029). String must be zero terminated.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
size_t
    LineTerminatorLength
    (
        char const*     String
    )
{
    size_t length = 0;

    if( '\n' == String[0] || '\r' == String[0] )
    {
        length = 1;
    }
    else if( '\xe2' == String[0] && '\x80' == String[1] && ( '\xa8' == String[2] || '\xa9' == String[2] ) )
    {
        // Line separator or paragraph separator
        length = 3;
    }

    return length;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  WhiteSpaceLength
//
//  Returns the number of bytes in the white space character that String starts with, or 0 if it does not start with
//  one. For json these are space, tab, line feed, and carriage return. Json5 adds vertical tab, form feed, non-breaking
//  space (U+00A0), the line and paragraph separators, and the byte order mark (U+FEFF). String must be zero terminated.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
size_t
    WhiteSpaceLength
    (
        char const*     String,
        bool            IsJson5
    )
{
    size_t length = 0;

    if( ' ' == String[0] || '\t' == String[0] || '\n' == String[0] || '\r' == String[0] )
    {
        length = 1;
    }
    else if( IsJson5 )
    {
        if( '\v' == String[0] || '\f' == String[0] )
        {
            length = 1;
        }
        else if( '\xc2' == String[0] && '\xa0' == String[1] )
        {
            // Non-breaking space
            length = 2;
        }
        else if( '\xef' == String[0] && '\xbb' == String[1] && '\xbf' == String[2] )
        {
            // Byte order mark
            length = 3;
        }
        else
        {
            // Line separator and paragraph separator
            length = LineTerminatorLength( String );
        }
    }

    return length;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SkipWhiteSpaceAndComments
//
//  Returns the index of the first character in JsonString, from StringIndex on, that is not white space and is not in a
//  comment. Comments are only skipped for json5. Returns JsonStringLength if there is nothing else left.
//  If that is because a multi line comment was not closed then *pUnclosedCommentIndex is set to where that comment
//  starts. It is not changed otherwise.
//  The index is returned, and not set through a pointer, because this is called for every item in the json. Reading it
//  back from memory after each call was enough to make parsing more than 10% slower.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
size_t
    SkipWhiteSpaceAndComments
    (
        char const*     JsonString,
        size_t          JsonStringLength,
        size_t          StringIndex,
        bool            IsJson5,
        size_t*         pUnclosedCommentIndex       // OPTIONAL
    )
{
    size_t index = StringIndex;
    bool finished = false;

    while( !finished && index < JsonStringLength )
    {
        char const* current = JsonString + index;
        size_t whiteSpaceLength = WhiteSpaceLength( current, IsJson5 );

        if( whiteSpaceLength > 0 )
        {
            index += whiteSpaceLength;
        }
        else if( IsJson5 && '/' == current[0] && '/' == current[1] )
        {
            // Single line comment. It ends at a line terminator, or at the end of the json.
            index += 2;
            while( index < JsonStringLength && 0 == LineTerminatorLength( JsonString + index ) )
            {
                index += 1;
            }
            index += LineTerminatorLength( JsonString + index );
        }
        else if( IsJson5 && '/' == current[0] && '*' == current[1] )
        {
            // Multi line comment. It only ends at the marker for that.
            size_t commentIndex = index;
            index += 2;
            while( index < JsonStringLength && !( '*' == JsonString[index] && '/' == JsonString[index+1] ) )
            {
                index += 1;
            }

            if( index < JsonStringLength )
            {
                index += 2;     // Skip the end of comment marker
            }
            else if( NULL != pUnclosedCommentIndex )
            {
                // Reached the end of the string without the comment being closed.
                *pUnclosedCommentIndex = commentIndex;
            }
        }
        else
        {
            finished = true;
        }
    }

    return index;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  DetectNewType
//
//  Parses the json string from current position until it reaches a new type.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    DetectNewType
    (
        char const*     JsonString,
        size_t          JsonStringLength,
        size_t          StringIndex,
        bool            IsJson5,
        size_t*         pNewStringIndex,
        JL_DATA_TYPE*   pNewType,
        size_t*         pErrorAtPos
    )
{
    JL_STATUS jlStatus;
    size_t commentIndex = JsonStringLength;     // Only changed if a comment is not closed
    size_t i;

    *pNewStringIndex = StringIndex;
    *pNewType = JL_DATA_TYPE_NONE;

    jlStatus = JL_STATUS_END_OF_DATA;
    i = SkipWhiteSpaceAndComments( JsonString, JsonStringLength, StringIndex, IsJson5, &commentIndex );
    if( i < JsonStringLength )
    {
        JL_DATA_TYPE newType = JL_DATA_TYPE_NONE;
        char currentChar = JsonString[i];
        char nextChar = JsonString[i+1];

        if( '{' == currentChar )
        {
            newType = JL_DATA_TYPE_DICTIONARY;
        }
        else if( '[' == currentChar )
        {
            newType = JL_DATA_TYPE_LIST;
        }
        else if( '\"' == currentChar )
        {
            newType = JL_DATA_TYPE_STRING;
        }
        else if( IsJson5 && '\'' == currentChar )
        {
            newType = JL_DATA_TYPE_STRING;
        }
        else if(    'f' == currentChar
                 || 't' == currentChar )
        {
            newType = JL_DATA_TYPE_BOOL;
        }
        else if(    ( currentChar >= '0' && currentChar <= '9' )
                 || '-' == currentChar
                 || ( '.' == currentChar && IsJson5 )
                 || ( '+' == currentChar && IsJson5 )
                 )
        {
            newType = JL_DATA_TYPE_NUMBER;
        }
        else if(    IsJson5
                 && (
                        ( ( 'i' == currentChar || 'I' == currentChar ) && ( 'n' == nextChar || 'N' == nextChar ) )
                     || ( ( 'n' == currentChar || 'N' == currentChar ) && ( 'a' == nextChar || 'A' == nextChar ) ) ) )
        {
            // Allow for "Infinity" or "NaN" for json5
            newType = JL_DATA_TYPE_NUMBER;
        }
        else if( 0 == strncmp( &JsonString[i], "null", 4 ) )
        {
            // If NULL type then we will just treat as a string as we have NULL strings.
            newType = JL_DATA_TYPE_STRING;
        }
        else
        {
            // Unexpected character at this time.
            jlStatus = JL_STATUS_INVALID_DATA;
            if( NULL != pErrorAtPos )
            {
                *pErrorAtPos = i;
            }
        }

        if( JL_DATA_TYPE_NONE != newType )
        {
            *pNewStringIndex = i;
            *pNewType = newType;
            jlStatus = JL_STATUS_SUCCESS;
        }
    }

    if( commentIndex < JsonStringLength )
    {
        // Reached the end of the string without the comment being closed.
        jlStatus = JL_STATUS_INVALID_DATA;
        if( NULL != pErrorAtPos )
        {
            *pErrorAtPos = commentIndex;
        }
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForNewType
//
//  Parses the json string from current position until it reaches a new type, and then adds the new type to the
//  stack. Returns JL_STATUS_END_OF_DATA if the end of the string is reached.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForNewType
    (
        ParseParameters*    Params,
        bool                IsJson5,
        size_t*             pErrorAtPos
    )
{
    JL_STATUS jlStatus;
    JL_DATA_TYPE newType = JL_DATA_TYPE_NONE;
    size_t newStringIndex;

    jlStatus = DetectNewType(
        Params->JsonString,
        Params->JsonStringLength,
        Params->StringIndex,
        IsJson5,
        &newStringIndex,
        &newType,
        pErrorAtPos );

    if( JL_STATUS_SUCCESS == jlStatus  &&  JL_DATA_TYPE_NONE != newType )
    {
        if( Params->StackIndex <= MAX_JSON_DEPTH )
        {
            Params->StringIndex = newStringIndex;
            Params->StackIndex += 1;
            ParseStack* stackItem = &Params->Stack[Params->StackIndex];
            memset( stackItem, 0, sizeof(*stackItem) );

            stackItem->Type = newType;
            jlStatus = JlCreateObjectWithTag( newType, Params->StringIndex, &stackItem->Object );
        }
        else
        {
            // JSON nesting too deep.
            jlStatus = JL_STATUS_JSON_NESTING_TOO_DEEP;
        }
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  VerifyOnlyTrailingWhiteSpace
//
//  Verify there is only white space left in this string
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    VerifyOnlyTrailingWhiteSpace
    (
        char const*         String,
        bool                IsJson5
    )
{
    JL_STATUS jlStatus;
    size_t len = strlen( String );
    size_t newIndex = 0;
    JL_DATA_TYPE newType = JL_DATA_TYPE_NONE;
    size_t errorAtPos = 0;

    // We should not be able to detect a new type, this should just scan through white space and comments that
    // may be trailing.
    jlStatus = DetectNewType( String, len, 0, IsJson5, &newIndex, &newType, &errorAtPos );
    if( JL_STATUS_END_OF_DATA == jlStatus )
    {
        // This is good, we should not have found anything
        jlStatus = JL_STATUS_SUCCESS;
    }
    else
    {
        // This is an error as we should not have found a type, or anything that is not a valid type either
        jlStatus = JL_STATUS_INVALID_DATA;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ConvertHexString
//
//  Converts the first StringLength characters of String from hex to a number. This can be up to 8. Returns
//  JL_STATUS_INVALID_DATA if any of them are not a hex digit (0-9,a-f,A-F).
//  This does not use sscanf because that starts by finding the end of the string. Here that is the end of the whole
//  json, so doing that for every escaped character would be very slow.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ConvertHexString
    (
        char const*     String,
        size_t          StringLength,
        uint32_t*       pNumber
    )
{
    JL_STATUS jlStatus = JL_STATUS_SUCCESS;
    uint32_t number = 0;

    for( size_t i=0; i<StringLength; i++ )
    {
        char const digit = String[i];
        number <<= 4;

        if( digit >= '0' && digit <= '9' )
        {
            number += digit - '0';
        }
        else if( digit >= 'a' && digit <= 'f' )
        {
            number += digit - 'a' + 10;
        }
        else if( digit >= 'A' && digit <= 'F' )
        {
            number += digit - 'A' + 10;
        }
        else
        {
            jlStatus = JL_STATUS_INVALID_DATA;
            break;
        }
    }

    *pNumber = number;

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ConvertEscapedUnicode
//
//  This takes a string starting AFTER the \u and processes the next 4 characters as a UTF-16 code. If it is part of
//  a surrogate pair then this will attempt to process the following 6 characters after that as \uxxxx for the second
//  part of pair.
//  *pNumExtraCharsRead will be set to number of characters read from String. This will be either 4 or 10.
//  *pProcessedStringPos will be incremented by the number of UTF-8 bytes that are added to ProcessedString. There is
//  no size parameter as we know that ProcessedString will always be large enough.
//  PRocessedString was originally allocated same length as original String, and a Unicode escape will be either 6 or
//  12 bytes in length which is more than any utf8 sequence.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ConvertEscapedUnicode
    (
        char const*         String,
        size_t              StringLength,
        char*               ProcessedString,
        size_t*             pProcessedStringPos,
        size_t*             pNumExtraCharsRead
    )
{
    JL_STATUS jlStatus;

    if( StringLength >= 4 )
    {
        uint32_t number = 0;
        jlStatus = ConvertHexString( String, 4, &number );
        if( JL_STATUS_SUCCESS == jlStatus )
        {
            if( number >= 0xD800 && number <= 0xDBFF )
            {
                // This is the high surrogate of a pair, so we need to be able to get the low surrogate next
                uint32_t highSurrogate = number;
                if( StringLength >= 10 )
                {
                    if( '\\' == String[4] && 'u' == String[5] )
                    {
                        uint32_t lowSurrogate = 0;
                        jlStatus = ConvertHexString( String+6, 4, &lowSurrogate );
                        if( JL_STATUS_SUCCESS == jlStatus )
                        {
                            if( lowSurrogate >= 0xDC00 && lowSurrogate <= 0xDFFF )
                            {
                                //  Now assemble the surrogate pairs into a single Unicode point
                                number = ( ( ( highSurrogate & 0x03ff ) << 10 )
                                          | ( lowSurrogate & 0x03ff ) )
                                        + 0x10000;

                                *pNumExtraCharsRead += 10;
                            }
                            else
                            {
                                // Second surrogate was also high. This is invalid
                                jlStatus = JL_STATUS_INVALID_DATA;
                            }
                        }
                    }
                    else
                    {
                        // Not a Unicode escape
                        jlStatus = JL_STATUS_INVALID_DATA;
                    }
                }
                else
                {
                    // Not enough room in string for the second half of surrogate pair.
                    jlStatus = JL_STATUS_INVALID_DATA;
                }
            }
            else if( number >= 0xDC00 && number <=0xDFFF )
            {
                // This is the low surrogate of a pair, this can not come first, so this is an invalid string
                jlStatus = JL_STATUS_INVALID_DATA;
            }
            else
            {
                // Regular UTF16 character in BMP plane.
                *pNumExtraCharsRead += 4;
                jlStatus = JL_STATUS_SUCCESS;
            }

            if( JL_STATUS_SUCCESS == jlStatus )
            {
                // number contains the unicode value, now encode it into utf8
                size_t numUtf8Bytes = 0;
                jlStatus = JlUnicodeValueToUtf8( number, ProcessedString+(*pProcessedStringPos), &numUtf8Bytes );
                if( JL_STATUS_SUCCESS == jlStatus )
                {
                    *pProcessedStringPos += numUtf8Bytes;
                }
            }
        }
    }
    else
    {
        // String is too short and does not contain 4 characters after the initial \u
        jlStatus = JL_STATUS_INVALID_DATA;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IsBareWordChar
//
//  Returns true if Character can be in a json5 bare word, which is a key that is not in quotes. These are the ASCII
//  letters, '_', and '$'. The digits are as well, unless IsFirst is true as a bare word can not start with one.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    IsBareWordChar
    (
        uint32_t            Character,
        bool                IsFirst
    )
{
    return     ( Character >= 'a' && Character <= 'z' )
            || ( Character >= 'A' && Character <= 'Z' )
            || '_' == Character
            || '$' == Character
            || ( !IsFirst && Character >= '0' && Character <= '9' );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseString
//
//  Parses the String as a string type in json. Returns a JlDataObject containing the string. *pAmountProcessed will
//  be set with the amount of the string consumed by the parse function (including end quote).
//  If IsJson5 is true then the string can have everything in it that json5 allows. These are escaped new lines, any
//  character being escaped, and control characters.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseString
    (
        char const*         String,
        size_t              StringLength,
        bool                IsJson5,
        size_t*             pAmountProcessed,
        char**              pProcessedString
    )
{
    JL_STATUS jlStatus;
    size_t strLength = 0;
    size_t strEndPos = 0;
    char* processedString = NULL;
    bool singleQuoted = '\'' == String[0] ? true : false;

    // Find end of string
    jlStatus = JL_STATUS_INVALID_DATA;
    for( size_t i=1; i<StringLength; i++ )      // Start at 1 to skip the first double quote
    {
        strEndPos = i;
        if( '\\' == String[i] )
        {
            // Skip next character
            i += 1;
            strLength += 1;
            if( IsJson5 )
            {
                // Check if we are escaping a crlf sequence
                if( '\r' == String[i] && '\n' == String[i+1] )
                {
                    i += 1;
                    strLength += 1;
                }
            }
        }
        else if(    ( !singleQuoted && '\"' == String[i] )
                 || (  singleQuoted && '\'' == String[i] ) )
        {
            jlStatus = JL_STATUS_SUCCESS;
            break;
        }
        else if(    (uint8_t)String[i] < 32
                 && !( IsJson5 && '\n' != String[i] && '\r' != String[i] ) )
        {
            // Control chars not allowed, other than in json5 where it is only new lines. The cast is needed because
            // char can be signed, and then the bytes of a non ASCII character are negative.
            jlStatus = JL_STATUS_INVALID_DATA;
            *pAmountProcessed = i;
            break;
        }
        strLength += 1;
    }

    if( JL_STATUS_SUCCESS == jlStatus )
    {
        // Allocate space for processed string
        size_t strPos = 0;
        processedString = JlAlloc( strLength + 1 );
        if( NULL != processedString )
        {
            // Process string
            for( size_t i=1; i<strEndPos; i++ )     // Skip first char which is the quote
            {
                char currentChar = String[i];

                if( '\\' == currentChar )
                {
                    // Escaped chars. (There will definitely be at least one character after this
                    // due to the way we parsed in previous loop)
                    char nextChar = String[i+1];
                    char nextNextChar = String[i+2];
                    if( 'n' == nextChar )
                    {
                        processedString[strPos] = '\n';
                        strPos += 1;
                    }
                    else if( 'r' == nextChar )
                    {
                        processedString[strPos] = '\r';
                        strPos += 1;
                    }
                    else if( 'f' == nextChar )
                    {
                        processedString[strPos] = '\f';
                        strPos += 1;
                    }
                    else if( 'b' == nextChar )
                    {
                        processedString[strPos] = '\b';
                        strPos += 1;
                    }
                    else if( 't' == nextChar )
                    {
                        processedString[strPos] = '\t';
                        strPos += 1;
                    }
                    else if( '\\' == nextChar )
                    {
                        processedString[strPos] = '\\';
                        strPos += 1;
                    }
                    else if( '/' == nextChar )
                    {
                        processedString[strPos] = '/';
                        strPos += 1;
                    }
                    else if( '\"' == nextChar )
                    {
                        processedString[strPos] = '\"';
                        strPos += 1;
                    }
                    else if( IsJson5 && '\'' == nextChar )
                    {
                        // Only json5 allows a single quote to be escaped
                        processedString[strPos] = '\'';
                        strPos += 1;
                    }
                    else if( 'u' == nextChar )
                    {
                        size_t numExtraCharsRead = 0;
                        // attempt to convert the escaped unicode value.
                        jlStatus = ConvertEscapedUnicode( String+i+2, strLength-i-1, processedString, &strPos, &numExtraCharsRead );
                        if( JL_STATUS_SUCCESS == jlStatus )
                        {
                            // skip the processed chars (note this is after the \u, we will also skip the \u part later)
                            // numCharsRead will be either 4 or 10 depending whether surrogate pairs were used/
                            i += numExtraCharsRead;
                        }
                        else
                        {
                            *pAmountProcessed = i;
                            break;
                        }
                    }
                    else if( IsJson5 && ( '\r' == nextChar || '\n' == nextChar ) )
                    {
                        // Escaped new lines are allowed, they get discarded
                        if( '\r' == nextChar && '\n' == nextNextChar )
                        {
                            // the Windows CR/LF was escaped without a separate escape for the \n
                            i += 1;  // skip the extra one
                        }
                    }
                    else if(    IsJson5
                             && '\xe2' == nextChar && '\x80' == nextNextChar
                             && ( '\xa8' == String[i+3] || '\xa9' == String[i+3] ) )
                    {
                        // Line separator and paragraph separator are also new lines, and are three bytes long
                        i += 2;  // skip the extra two
                    }
                    else if( IsJson5 && 'v' == nextChar )
                    {
                        processedString[strPos] = '\v';
                        strPos += 1;
                    }
                    else if( IsJson5 && ( '0' == nextChar || 'x' == nextChar ) )
                    {
                        // A character as two hex digits, or the character zero which can't have another digit after it
                        uint32_t value = 0;
                        size_t numUtf8Bytes = 0;

                        if( 'x' == nextChar )
                        {
                            jlStatus = ConvertHexString( String+i+2, 2, &value );
                        }
                        else if( nextNextChar >= '0' && nextNextChar <= '9' )
                        {
                            jlStatus = JL_STATUS_INVALID_DATA;
                        }

                        if( JL_STATUS_SUCCESS == jlStatus )
                        {
                            if( 'x' == nextChar )
                            {
                                i += 2;  // skip the digits
                            }
                            jlStatus = JlUnicodeValueToUtf8( value, processedString+strPos, &numUtf8Bytes );
                            strPos += numUtf8Bytes;
                        }
                        if( JL_STATUS_SUCCESS != jlStatus )
                        {
                            *pAmountProcessed = i;
                            break;
                        }
                    }
                    else if( IsJson5 && !( nextChar >= '1' && nextChar <= '9' ) )
                    {
                        // Any other character is itself.
                        processedString[strPos] = nextChar;
                        strPos += 1;
                    }
                    else
                    {
                        // Invalid escape char
                        jlStatus = JL_STATUS_INVALID_DATA;
                        *pAmountProcessed = i;
                        break;
                    }
                    i += 1;  // Skip the char after the initial backslash as we have processed it
                }
                else
                {
                    processedString[strPos] = currentChar;
                    strPos += 1;
                }
            }

            if( JL_STATUS_SUCCESS == jlStatus )
            {
                *pProcessedString = processedString;
                *pAmountProcessed = strEndPos + 1;      // Also skip the ending quote
            }
            else
            {
                JlFree( processedString );
            }
        }
        else
        {
            jlStatus = JL_STATUS_OUT_OF_MEMORY;
        }
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseBareWord
//
//  Parses the json5 bare word at the start of String, which is a key that is not in quotes. *pProcessedString is set to
//  a new string containing the key, and *pAmountProcessed to the number of characters that it took up in String.
//
//  A bare word is a name as defined by ECMAScript 5.1. It is made of letters, digits, '_', and '$', and does not start
//  with a digit. Any of its characters can be written as \uXXXX, but only if it is a character that could have been
//  there without being escaped. No other escape is allowed. Neither is half of a surrogate pair, as that is not
//  a letter.
//
//  Only the ASCII letters are known here. A letter outside of ASCII has to be escaped, and it is not checked that an
//  escaped character outside of ASCII is a letter.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseBareWord
    (
        char const*         String,
        size_t              StringLength,
        size_t*             pAmountProcessed,
        char**              pProcessedString
    )
{
    JL_STATUS jlStatus;
    size_t length = 0;
    char* processedString = NULL;

    // Find the end of the bare word. An escape is a backslash followed by characters that can be in a bare word, so it
    // ends at the first character that is neither of those.
    while( length < StringLength && ( '\\' == String[length] || IsBareWordChar( (uint8_t)String[length], false ) ) )
    {
        length += 1;
    }

    // An escape is longer than the character that it is for, so the key is never longer than this.
    processedString = JlAlloc( length + 1 );
    if( NULL != processedString )
    {
        size_t index = 0;
        size_t keyLength = 0;

        jlStatus = length > 0 ? JL_STATUS_SUCCESS : JL_STATUS_INVALID_DATA;
        while( JL_STATUS_SUCCESS == jlStatus && index < length )
        {
            bool isFirst = ( 0 == index );

            if( '\\' != String[index] )
            {
                // This can only be wrong by being a digit at the start
                if( IsBareWordChar( (uint8_t)String[index], isFirst ) )
                {
                    processedString[keyLength] = String[index];
                    keyLength += 1;
                    index += 1;
                }
                else
                {
                    jlStatus = JL_STATUS_INVALID_DATA;
                }
            }
            else if( length - index >= 6 && 'u' == String[index+1] )
            {
                uint32_t character = 0;
                size_t numUtf8Bytes = 0;

                jlStatus = ConvertHexString( String + index + 2, 4, &character );
                if( JL_STATUS_SUCCESS == jlStatus )
                {
                    bool isSurrogate = ( character >= 0xD800 && character <= 0xDFFF );
                    if( isSurrogate || ( character < 0x80 && !IsBareWordChar( character, isFirst ) ) )
                    {
                        jlStatus = JL_STATUS_INVALID_DATA;
                    }
                }

                if( JL_STATUS_SUCCESS == jlStatus )
                {
                    jlStatus = JlUnicodeValueToUtf8( character, processedString + keyLength, &numUtf8Bytes );
                    keyLength += numUtf8Bytes;
                    index += 6;
                }
            }
            else
            {
                // An escape that is not \uXXXX, or there are not enough characters left for one
                jlStatus = JL_STATUS_INVALID_DATA;
            }
        }

        if( JL_STATUS_SUCCESS == jlStatus )
        {
            *pProcessedString = processedString;
            *pAmountProcessed = length;
        }
        else
        {
            JlFree( processedString );
        }
    }
    else
    {
        jlStatus = JL_STATUS_OUT_OF_MEMORY;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForString
//
//  Parses the Json string at current position as a string (after the first double quotes)
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForString
    (
        ParseParameters*    Params,
        size_t*             pErrorAtPos
    )
{
    JL_STATUS jlStatus;
    char* processedString = NULL;
    char const* stringStart = Params->JsonString + Params->StringIndex;
    size_t maxStringLen = Params->JsonStringLength - Params->StringIndex;
    size_t actualStringLen = 0;

    // Check if this is a json null
    jlStatus = JL_STATUS_NOT_FOUND;
    if( maxStringLen >= 4 )
    {
        if( memcmp( stringStart, "null", 4 ) == 0 )
        {
            // We already have a string object created, so just leave it and it will be left as NULL.
            Params->Stack[Params->StackIndex].FinishedProcessing = true;
            Params->StringIndex += 4;
            jlStatus = JL_STATUS_SUCCESS;
        }
    }

    if( JL_STATUS_NOT_FOUND == jlStatus )
    {
        // Now treat as a normal string
        jlStatus = ParseString( stringStart, maxStringLen, Params->IsJson5, &actualStringLen, &processedString );
        if( JL_STATUS_SUCCESS == jlStatus )
        {
            Params->StringIndex += actualStringLen;

            // Set string in object (was already setup as a string object)
            Params->Stack[Params->StackIndex].FinishedProcessing = true;
            jlStatus = JlSetObjectString( Params->Stack[Params->StackIndex].Object, processedString );

            JlFree( processedString );
        }
        else
        {
            if( actualStringLen > 0 )
            {
                // If an error occured in the middle of the string, this will be set to where the error happened.
                if( NULL != pErrorAtPos )
                {
                    *pErrorAtPos = Params->StringIndex + actualStringLen;
                }
            }
        }
    }

    if( JL_STATUS_SUCCESS != jlStatus )
    {
        (void) JlFreeObjectTree( &Params->Stack[Params->StackIndex].Object );
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  CountDigits
//
//  Returns the number of digits at the start of String. If IsHex is true then this counts hex digits
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
size_t
    CountDigits
    (
        char const*         String,
        bool                IsHex
    )
{
    size_t count = 0;

    while(     ( String[count] >= '0' && String[count] <= '9' )
            || ( IsHex && String[count] >= 'a' && String[count] <= 'f' )
            || ( IsHex && String[count] >= 'A' && String[count] <= 'F' ) )
    {
        count += 1;
    }

    return count;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  CountLetters
//
//  Returns the number of letters at the start of String.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
size_t
    CountLetters
    (
        char const*         String
    )
{
    size_t count = 0;

    while(     ( String[count] >= 'a' && String[count] <= 'z' )
            || ( String[count] >= 'A' && String[count] <= 'Z' ) )
    {
        count += 1;
    }

    return count;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  CanFollowNumber
//
//  Returns true if String starts with something that is allowed to be directly after a number.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    CanFollowNumber
    (
        char const*         String,
        bool                IsJson5
    )
{
    return     0 == String[0]
            || WhiteSpaceLength( String, IsJson5 ) > 0
            || ',' == String[0]
            || '}' == String[0]
            || ']' == String[0]
            || ( IsJson5 && '/' == String[0] );     // Comment
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseOutNumberString
//
//  Finds the number at the start of String, which must be zero terminated. Returns JL_STATUS_INVALID_DATA if it is
//  not a valid number. If it is then *pProcessedString is set to a new string containing only the number, and
//  *pAmountProcessed to the number of characters it took up in String. The number will not have a leading '+' as
//  that is removed.
//
//  A number in json is:
//       [-] digits [. digits] [e [+ or -] digits]
//  The digits at the start can not have any extra leading zeros.
//  Json5 also allows:
//       A leading '+'
//       The digits to be missing from one side of the decimal point, but not both.
//       Hex numbers, which are 0x followed by up to 16 hex digits (the most that fits in 64 bits)
//       Infinity or NaN. This accepts any word here, as JlSetObjectNumberString checks if it is one that it knows.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseOutNumberString
    (
        char const*         String,
        bool                IsJson5,
        size_t*             pAmountProcessed,
        char**              pProcessedString
    )
{
    JL_STATUS jlStatus;
    size_t index = 0;
    bool isValid;

    if( '-' == String[0]  ||  ( IsJson5 && '+' == String[0] ) )
    {
        index += 1;
    }

    if( IsJson5 && '0' == String[index] && ( 'x' == String[index+1] || 'X' == String[index+1] ) )
    {
        // Hex number
        size_t numDigits = CountDigits( String + index + 2, true );
        isValid = numDigits > 0 && numDigits <= 16;
        index += 2 + numDigits;
    }
    else if( IsJson5 && CountLetters( String + index ) > 0 )
    {
        // Infinity or NaN
        isValid = true;
        index += CountLetters( String + index );
    }
    else
    {
        // Decimal number
        size_t numDigitsBeforePoint = CountDigits( String + index, false );
        size_t numDigitsAfterPoint = 0;
        bool hasPoint = false;

        isValid = !( '0' == String[index] && numDigitsBeforePoint > 1 );    // Extra leading zeros
        index += numDigitsBeforePoint;

        if( '.' == String[index] )
        {
            hasPoint = true;
            numDigitsAfterPoint = CountDigits( String + index + 1, false );
            index += 1 + numDigitsAfterPoint;
        }

        if( IsJson5 )
        {
            isValid = isValid && ( numDigitsBeforePoint > 0 || numDigitsAfterPoint > 0 );
        }
        else
        {
            isValid = isValid && numDigitsBeforePoint > 0 && ( !hasPoint || numDigitsAfterPoint > 0 );
        }

        if( 'e' == String[index] || 'E' == String[index] )
        {
            index += 1;
            if( '-' == String[index] || '+' == String[index] )
            {
                index += 1;
            }

            size_t numExponentDigits = CountDigits( String + index, false );
            isValid = isValid && numExponentDigits > 0;
            index += numExponentDigits;
        }
    }

    if( isValid && CanFollowNumber( String + index, IsJson5 ) )
    {
        // Copy out number string into newly allocated string buffer
        size_t numSkippedChars = '+' == String[0] ? 1 : 0;
        char* processedString = JlAlloc( index - numSkippedChars + 1 );
        if( NULL != processedString )
        {
            memcpy( processedString, String + numSkippedChars, index - numSkippedChars );
            *pProcessedString = processedString;
            *pAmountProcessed = index;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_OUT_OF_MEMORY;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_DATA;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForNumber
//
//  Parses the Json string at current position as a number
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForNumber
    (
        ParseParameters*    Params
    )
{
    JL_STATUS jlStatus;
    char* processedString = NULL;
    char const* stringStart = Params->JsonString + Params->StringIndex;
    size_t actualStringLen = 0;

    jlStatus = ParseOutNumberString( stringStart, Params->IsJson5, &actualStringLen, &processedString );
    if( JL_STATUS_SUCCESS == jlStatus )
    {
        Params->StringIndex += actualStringLen;

        // Set number in object (was already setup as a number object)
        Params->Stack[Params->StackIndex].FinishedProcessing = true;
        jlStatus = JlSetObjectNumberString( Params->Stack[Params->StackIndex].Object, processedString );

        JlFree( processedString );
    }

    if( JL_STATUS_SUCCESS != jlStatus )
    {
        (void) JlFreeObjectTree( &Params->Stack[Params->StackIndex].Object );
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForBool
//
//  Parses the Json string at current position as a number
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForBool
    (
        ParseParameters*    Params
    )
{
    JL_STATUS jlStatus;
    char const* stringStart = Params->JsonString + Params->StringIndex;
    size_t maxStringLen = Params->JsonStringLength - Params->StringIndex;
    size_t actualStringLen = 0;
    bool boolValue = false;

    // Check for "true"
    if(     maxStringLen >= 4
        &&  0 == memcmp( stringStart, "true", 4 ) )
    {
        jlStatus = JL_STATUS_SUCCESS;
        actualStringLen = 4;
        boolValue = true;
    }
    else if(    maxStringLen >= 5
            &&  0 == memcmp( stringStart, "false", 5 ) )
    {
        jlStatus = JL_STATUS_SUCCESS;
        actualStringLen = 5;
        boolValue = false;
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_DATA;
    }

    if( JL_STATUS_SUCCESS == jlStatus )
    {
        Params->StringIndex += actualStringLen;

        // Set bool in object (was already setup as a bool object)
        Params->Stack[Params->StackIndex].FinishedProcessing = true;
        jlStatus = JlSetObjectBool( Params->Stack[Params->StackIndex].Object, boolValue );
    }

    if( JL_STATUS_SUCCESS != jlStatus )
    {
        (void) JlFreeObjectTree( &Params->Stack[Params->StackIndex].Object );
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SkipWhiteSpace
//
//  Fast forwards the StringIndex in Params until reaches the next character that is not white space or in a comment,
//  and returns that character in *pNextChar. Returns JL_STATUS_END_OF_DATA if there isn't one, which includes when a
//  comment is not closed.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    SkipWhiteSpace
    (
        ParseParameters*    Params,
        char*               pNextChar
    )
{
    JL_STATUS jlStatus;

    Params->StringIndex = SkipWhiteSpaceAndComments(
        Params->JsonString,
        Params->JsonStringLength,
        Params->StringIndex,
        Params->IsJson5,
        NULL );
    if( Params->StringIndex < Params->JsonStringLength )
    {
        // First non whitespace/comment
        *pNextChar = Params->JsonString[Params->StringIndex];
        jlStatus = JL_STATUS_SUCCESS;
    }
    else
    {
        jlStatus = JL_STATUS_END_OF_DATA;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForList
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForList
    (
        ParseParameters*    Params,
        size_t*             pErrorAtPos     // OPTIONAL
    )
{
    JL_STATUS jlStatus;
    ParseStack* currentStack = &Params->Stack[Params->StackIndex];
    char nextChar;

    if( !currentStack->ProcessedFirstItem )
    {
        // Skip past opening square bracket
        Params->StringIndex += 1;
    }

    jlStatus = SkipWhiteSpace( Params, &nextChar );
    if( JL_STATUS_SUCCESS == jlStatus )
    {
        if( !currentStack->PrevScanComma )
        {
            if( ']' == nextChar )
            {
                // End of array
                currentStack->FinishedProcessing = true;
                Params->StringIndex += 1;
            }
            else if( ',' == nextChar )
            {
                if( ! currentStack->ProcessedFirstItem )
                {
                    // Should not be a comma before first item
                    jlStatus = JL_STATUS_INVALID_DATA;
                }
                else
                {
                    Params->StringIndex += 1;
                    currentStack->PrevScanComma = true;
                }
            }
            else
            {
                if( currentStack->ProcessedFirstItem )
                {
                    // After first item we need to have a comma or a end bracket after
                    // the data.
                    jlStatus = JL_STATUS_INVALID_DATA;
                }
                else
                {
                    currentStack->ScanForSubObjects = true;
                }
            }
        }
        else
        {
            // If in last scan we had a comma then we must not have a comma again or an end bracket unless
            // its Json5
            if(     ',' == nextChar
                ||  ( ']' == nextChar && !Params->IsJson5 ) )
            {
                jlStatus = JL_STATUS_INVALID_DATA;
            }
            else if( ']' == nextChar && Params->IsJson5 )
            {
                // Allowed an end bracket after a trailing comma in Json5
                currentStack->FinishedProcessing = true;
                Params->StringIndex += 1;
            }
            else
            {
                currentStack->ScanForSubObjects = true;
                currentStack->PrevScanComma = false;
            }
        }

        currentStack->ProcessedFirstItem = true;
    }

    if(     JL_STATUS_SUCCESS != jlStatus
        &&  NULL != pErrorAtPos
        &&  0 == *pErrorAtPos )
    {
        *pErrorAtPos = Params->StringIndex;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseKeyName
//
//  Parses the KeyName from the json string.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseKeyName
    (
        ParseParameters*    Params,
        bool                IsBareWord
    )
{
    JL_STATUS jlStatus;
    size_t amountProcessed = 0;
    char const* keyStart = Params->JsonString + Params->StringIndex;
    size_t maxKeyLen = Params->JsonStringLength - Params->StringIndex;
    char** pKeyName = &Params->Stack[Params->StackIndex].CurrentKeyName;

    if( IsBareWord )
    {
        jlStatus = ParseBareWord( keyStart, maxKeyLen, &amountProcessed, pKeyName );
    }
    else
    {
        jlStatus = ParseString( keyStart, maxKeyLen, Params->IsJson5, &amountProcessed, pKeyName );
    }

    if( JL_STATUS_SUCCESS == jlStatus )
    {
        Params->Stack[Params->StackIndex].CurrentKeyStringIndex = Params->StringIndex;
        Params->StringIndex += amountProcessed;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ParseForDictionary
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ParseForDictionary
    (
        ParseParameters*    Params,
        size_t*             pErrorAtPos     // OPTIONAL
    )
{
    JL_STATUS jlStatus;
    ParseStack* currentStack = &Params->Stack[Params->StackIndex];
    char nextChar;

    if( !currentStack->ProcessedFirstItem )
    {
        // Skip past opening curly bracket
        Params->StringIndex += 1;
        currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_KEY;
    }

    jlStatus = SkipWhiteSpace( Params, &nextChar );
    if( JL_STATUS_SUCCESS == jlStatus )
    {
        if( DICT_SCAN_STATE_NEED_KEY == currentStack->DictionaryScanState )
        {
            if(     '\"' == nextChar
                ||  ( Params->IsJson5 && '\'' == nextChar ) )
            {
                // Read key
                jlStatus = ParseKeyName( Params, false );
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_COLON;
            }
            else if( Params->IsJson5 && ( '\\' == nextChar || IsBareWordChar( (uint8_t)nextChar, true ) ) )
            {
                // Json5 bareword key, which can start with an escaped character
                jlStatus = ParseKeyName( Params, true );
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_COLON;
            }
            else if( '}' == nextChar && ( !currentStack->ProcessedFirstItem || Params->IsJson5 ) )
            {
                // This means an empty dictionary or, in Json5, there was a trailing comma
                currentStack->FinishedProcessing = true;
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NONE;
                Params->StringIndex += 1;   // Move past end curly bracket
            }
            else
            {
                jlStatus = JL_STATUS_INVALID_DATA;
            }
        }
        else if( DICT_SCAN_STATE_NEED_COLON == currentStack->DictionaryScanState )
        {
            if( ':' == nextChar )
            {
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_VALUE;
                currentStack->ScanForSubObjects = true;
                Params->StringIndex += 1;   // Move past colon
            }
            else
            {
                jlStatus = JL_STATUS_INVALID_DATA;
            }
        }
        else if( DICT_SCAN_STATE_NEED_VALUE == currentStack->DictionaryScanState )
        {
            // We will have added object already because ScanForSubObjects was set and
            // value processed in main loop. So we just need to skip on to the next state
            currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_COMMA_OR_END;
            currentStack->ScanForSubObjects = false;
        }
        else if( DICT_SCAN_STATE_NEED_COMMA_OR_END == currentStack->DictionaryScanState )
        {
            if( ',' == nextChar )
            {
                // Set back to scanning for a new keyname
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NEED_KEY;
                Params->StringIndex += 1;   // Move past comma
            }
            else if( '}' == nextChar )
            {
                // End dictionary
                currentStack->FinishedProcessing = true;
                currentStack->DictionaryScanState = DICT_SCAN_STATE_NONE;
                Params->StringIndex += 1;   // Move past end curly bracket
            }
            else
            {
                jlStatus = JL_STATUS_INVALID_DATA;
            }
        }

        if(     JL_STATUS_SUCCESS != jlStatus
            &&  NULL != currentStack->CurrentKeyName )
        {
            JlFree( currentStack->CurrentKeyName );
            currentStack->CurrentKeyName = NULL;
        }

        currentStack->ProcessedFirstItem = true;

        if(     JL_STATUS_SUCCESS != jlStatus
            &&  NULL != pErrorAtPos
            &&  0 == *pErrorAtPos )
        {
            *pErrorAtPos = Params->StringIndex;
        }
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  AttachStackObjectToPreviousObject
//
//  Attaches the latest object in the stack to the previous object if the previous one is a list or dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    AttachStackObjectToPreviousObject
    (
        ParseStack*     Stack,
        int32_t         StackIndex,
        size_t*         pErrorAtPos
    )
{
    JL_STATUS jlStatus;

    if( StackIndex > 0 )
    {
        ParseStack* currentStackItem = &Stack[StackIndex];
        ParseStack* prevStackItem = &Stack[StackIndex-1];

        if( JL_DATA_TYPE_LIST == prevStackItem->Type )
        {
            jlStatus = JlAttachObjectToListObject( prevStackItem->Object, currentStackItem->Object );
        }
        else if( JL_DATA_TYPE_DICTIONARY == prevStackItem->Type )
        {
            jlStatus = JlAttachObjectToDictionaryObject( prevStackItem->Object, prevStackItem->CurrentKeyName, currentStackItem->Object );
            if(     JL_STATUS_SUCCESS != jlStatus
                &&  NULL != pErrorAtPos )
            {
                *pErrorAtPos = prevStackItem->CurrentKeyStringIndex;
            }
            JlFree( prevStackItem->CurrentKeyName );
            prevStackItem->CurrentKeyName = NULL;
        }
        else
        {
            // nothing to attach it to. This occurs when the root object in the json is not a dictionary or list
            jlStatus = JL_STATUS_SUCCESS;
        }
    }
    else
    {
        // nothing to attach it to. This occurs when the root object in the json is not a dictionary or list
        jlStatus = JL_STATUS_SUCCESS;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PUBLIC FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlParseJson
//
//  Parses JSON 5 in a string and returns a JlDataObject representing it.
//  If an error occurs (other than JL_STATUS_INVALID_PARAMETER) then *pErrorAtPos will be set with the position
//  within JsonString where the error occurred. pErrorAtPos is an OPTIONAL parameter
//  If string JSON 1 parsing is required use JlParseJsonEx
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlParseJson
    (
        char const*     JsonString,
        JlDataObject**  pRootObject,
        size_t*         pErrorAtPos
    )
{
    return JlParseJsonEx( JsonString, true, pRootObject, pErrorAtPos );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlParseJsonEx
//
//  Parses JSON in a string and returns a JlDataObject representing it.
//  If an error occurs (other than JL_STATUS_INVALID_PARAMETER) then *pErrorAtPos will be set with the position
//  within JsonString where the error occurred. pErrorAtPos is an OPTIONAL parameter.
//  If IsJson5 is true then JSON 5 parsing will be done, otherwise strict JSON 1 parsing.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlParseJsonEx
    (
        char const*     JsonString,
        bool            IsJson5,
        JlDataObject**  pRootObject,
        size_t*         pErrorAtPos
    )
{
    JL_STATUS jlStatus;

    if(     NULL != JsonString
        &&  NULL != pRootObject )
    {
        size_t prevStringIndex = 0;
        ParseParameters params = { 0 };
        params.JsonString = JsonString;
        params.JsonStringLength = strlen( JsonString );
        params.StringIndex = 0;
        params.IsJson5 = IsJson5;
        // Stack is allocated 2 more because we don't use the first element and we need an extra one to contain the last list
        // or dictionary nest levels items.
        params.Stack = JlAlloc( sizeof(ParseStack) * (MAX_JSON_DEPTH+2) );

        if( NULL != pErrorAtPos )
        {
            *pErrorAtPos = 0;
        }

        if( NULL != params.Stack )
        {
            // Setup first item in stack as the "none" type (for whitespace). When this is popped off we
            // will have finished.
            params.StackIndex = 0;
            params.Stack[0].Type = JL_DATA_TYPE_NONE;
            params.Stack[0].ScanForSubObjects = true;

            jlStatus = JL_STATUS_SUCCESS;
            while( params.StackIndex >= 0  &&  JL_STATUS_SUCCESS == jlStatus )
            {
                ParseStack* stackItem = &params.Stack[params.StackIndex];

                if( ! stackItem->FinishedProcessing )
                {
                    prevStringIndex = params.StringIndex;
                    if( params.Stack[params.StackIndex].ScanForSubObjects )
                    {
                        if( JL_DATA_TYPE_NONE == params.Stack[params.StackIndex].Type )
                        {
                            // Note we must mark it finished first because ParseForNewType will adjust StackIndex
                            stackItem->FinishedProcessing = true;
                            stackItem->ScanForSubObjects = false;
                        }
                        // Turn off scanning for sub objects as we will need to go back to list or dictionary
                        // processing between objects
                        stackItem->ScanForSubObjects = false;

                        jlStatus = ParseForNewType( &params, IsJson5, pErrorAtPos );
                    }
                    else if( JL_DATA_TYPE_STRING == stackItem->Type )
                    {
                        jlStatus = ParseForString( &params, pErrorAtPos );
                    }
                    else if( JL_DATA_TYPE_NUMBER == stackItem->Type )
                    {
                        jlStatus = ParseForNumber( &params );
                    }
                    else if( JL_DATA_TYPE_BOOL == stackItem->Type )
                    {
                        jlStatus = ParseForBool( &params );
                    }
                    else if( JL_DATA_TYPE_LIST == stackItem->Type )
                    {
                        jlStatus = ParseForList( &params, pErrorAtPos );
                    }
                    else if( JL_DATA_TYPE_DICTIONARY == stackItem->Type )
                    {
                        jlStatus = ParseForDictionary( &params, pErrorAtPos );
                    }

                }
                else
                {
                    // Attempt to attach this object to previous level (if its a list or dictionary)
                    jlStatus = AttachStackObjectToPreviousObject( params.Stack, params.StackIndex, pErrorAtPos );
                    if( JL_STATUS_SUCCESS == jlStatus )
                    {
                        // Finished with this level. So pop off the stack
                        params.StackIndex -= 1;
                    }
                    else
                    {
                        // Nothing owns this object, so leave it on the stack to be freed with the others below.
                    }
                }
            }

            if( JL_STATUS_SUCCESS == jlStatus )
            {
                // Verify that there is nothing but white space after the final object.
                jlStatus = VerifyOnlyTrailingWhiteSpace( JsonString + params.StringIndex, IsJson5 );
                if( JL_STATUS_SUCCESS != jlStatus )
                {
                    // At this point we have a full object tree created, but the params are now
                    // reset. So modify index so it will remove the full tree (at index 1)
                    params.StackIndex = 1;

                    if( NULL != pErrorAtPos )
                    {
                        *pErrorAtPos = params.StringIndex;
                    }
                }
            }

            if( JL_STATUS_SUCCESS == jlStatus )
            {
                // Get root object (in index position 1)
                *pRootObject = params.Stack[1].Object;
            }
            else
            {
                // Free object tree created so far
                for( int32_t i=params.StackIndex; i>0; i-- )
                {
                    (void) JlFreeObjectTree( &params.Stack[i].Object );
                    if( NULL != params.Stack[i].CurrentKeyName )
                    {
                        JlFree( params.Stack[i].CurrentKeyName );
                        params.Stack[i].CurrentKeyName = NULL;
                    }
                }
            }

            JlFree( params.Stack );
        }
        else
        {
            jlStatus = JL_STATUS_OUT_OF_MEMORY;
        }

        if( JL_STATUS_SUCCESS != jlStatus )
        {
            // If optional parameter was provided, then set the position of the error in the string.
            if(     NULL != pErrorAtPos
                &&  0 == *pErrorAtPos )
            {
                *pErrorAtPos = prevStringIndex;
            }
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}
