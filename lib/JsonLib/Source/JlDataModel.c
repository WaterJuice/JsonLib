////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JsonLib
//
//  This module provides functions for creating a data model suitable for representing a JSON file. The base type
//  JlDataObject* represents a data object tree. It may contain a single data type such as a string or number, or
//  a dictionary or list which contains other data objects.
//
//  This is free and unencumbered software released into the public domain - November 2019 waterjuice.org
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IMPORTS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "JlDataModel.h"
#include "JsonLib.h"
#include "JlLinkedLists.h"
#include "JlMemory.h"
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <float.h>
#include <locale.h>
#include <math.h>

#ifndef _MSC_VER
    #include <inttypes.h>
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  DEFINES
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef _MSC_VER
    #define PRIu64 "llu"
    #define PRId64 "lld"
    #define PRIx64 "llx"
    #define isnan _isnan
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TYPES
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct JlNumber
{
    JL_NUM_TYPE     Type;
    union
    {
        // JL_NUM_TYPE_UNSIGNED
        uint64_t    u64;
        // JL_NUM_TYPE_SIGNED
        int64_t     s64;
        // JL_NUM_TYPE_FLOAT
        double      f64;
    };
    bool            IsHex;              // Only relevant when Type is JL_NUM_TYPE_UNSIGNED
    bool            IsNegativeZero;     // Only relevant when Type is JL_NUM_TYPE_SIGNED and s64 is 0
};

struct JlListItem
{
    JlListItem*     Next;
    JlList*         ParentList;
    JlDataObject*   Object;
};

struct JlList
{
    uint32_t        Count;

    JlListItem*     ListHead;
    JlListItem*     ListTail;
};

struct JlDictionaryItem
{
    // All of the items are in a list, in the order that they were added
    JlDictionaryItem*   Next;
    JlDictionaryItem*   Prev;

    // They are also all in a tree sorted by KeyName, so that one can be found without looking at all of them.
    // See the comment at TreeSkew
    JlDictionaryItem*   TreeLeft;
    JlDictionaryItem*   TreeRight;
    uint32_t            TreeLevel;

    JlDictionary*       ParentDictionary;
    char*               KeyName;
    JlDataObject*       Object;
};

struct JlDictionary
{
    JlDictionaryItem*   DictionaryHead;
    JlDictionaryItem*   DictionaryTail;
    JlDictionaryItem*   TreeRoot;
};

struct JlDataObject
{
    JL_DATA_TYPE    Type;
    size_t          Tag;        // Used for tracking original Json character position

    union
    {
        // JL_DATA_TYPE_STRING
        char*           String;

        // JL_DATA_TYPE_NUMBER
        JlNumber        Number;

        // JL_DATA_TYPE_BOOL
        bool            Boolean;

        // JL_DATA_TYPE_LIST
        JlList          List;

        // JL_DATA_TYPE_DICTIONARY
        JlDictionary    Dictionary;
    };
};

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PRIVATE FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IsDataTypeValid
//
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    IsDataTypeValid
    (
        JL_DATA_TYPE    Type
    )
{
    if(     Type > JL_DATA_TYPE_NONE
        &&  Type <= JL_DATA_TYPE_MAX_VALUE )
    {
        return true;
    }
    else
    {
        return false;
    }
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeSkew
//
//  The items in a dictionary are kept in an AA tree. This is a type of balanced binary tree, where finding, adding,
//  or removing an item never has to look at more than about 2 * log2(n) items whatever the key names are. That is
//  important because the keys can come from untrusted input.
//  Each item has a level. This is 1 for an item with nothing below it. An item to the left is always one level
//  lower. One to the right can be at the same level, but there can not be two of those in a row.
//
//  TreeSkew and TreeSplit put this right at one item after something below it has changed. They return the item
//  that is now at the top in place of Item.
//  TreeSkew is for when the item to the left is at the same level. That item is moved to the top.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeSkew
    (
        JlDictionaryItem*   Item
    )
{
    JlDictionaryItem* top = Item;

    if(     NULL != Item
        &&  NULL != Item->TreeLeft
        &&  Item->TreeLeft->TreeLevel == Item->TreeLevel )
    {
        top = Item->TreeLeft;
        Item->TreeLeft = top->TreeRight;
        top->TreeRight = Item;
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeSplit
//
//  This is for when the next two items to the right are both at the same level. The middle one of the three is
//  moved to the top and up a level. See TreeSkew
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeSplit
    (
        JlDictionaryItem*   Item
    )
{
    JlDictionaryItem* top = Item;

    if(     NULL != Item
        &&  NULL != Item->TreeRight
        &&  NULL != Item->TreeRight->TreeRight
        &&  Item->TreeRight->TreeRight->TreeLevel == Item->TreeLevel )
    {
        top = Item->TreeRight;
        Item->TreeRight = top->TreeLeft;
        top->TreeLeft = Item;
        top->TreeLevel += 1;
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeAdd
//
//  Adds NewItem to the tree that has Item at the top (which is NULL if it is empty). The key must not already be in
//  the tree. Returns the item that is now at the top.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeAdd
    (
        JlDictionaryItem*   Item,
        JlDictionaryItem*   NewItem
    )
{
    JlDictionaryItem* top;

    if( NULL == Item )
    {
        NewItem->TreeLeft = NULL;
        NewItem->TreeRight = NULL;
        NewItem->TreeLevel = 1;
        top = NewItem;
    }
    else
    {
        if( strcmp( NewItem->KeyName, Item->KeyName ) < 0 )
        {
            Item->TreeLeft = TreeAdd( Item->TreeLeft, NewItem );
        }
        else
        {
            Item->TreeRight = TreeAdd( Item->TreeRight, NewItem );
        }
        top = TreeSplit( TreeSkew( Item ) );
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeFixAfterRemove
//
//  Puts the levels right at Item after something below it has been removed. Returns the item that is now at the
//  top.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeFixAfterRemove
    (
        JlDictionaryItem*   Item
    )
{
    JlDictionaryItem* top = Item;
    uint32_t leftLevel = NULL != Item->TreeLeft ? Item->TreeLeft->TreeLevel : 0;
    uint32_t rightLevel = NULL != Item->TreeRight ? Item->TreeRight->TreeLevel : 0;
    uint32_t level = 1 + ( leftLevel < rightLevel ? leftLevel : rightLevel );

    if( level < Item->TreeLevel )
    {
        // Item is too high now, so move it down along with the one to the right if that was at the same level.
        Item->TreeLevel = level;
        if( rightLevel > level )
        {
            Item->TreeRight->TreeLevel = level;
        }

        // There could now be up to five items in a row which are all at this level
        top = TreeSkew( Item );
        top->TreeRight = TreeSkew( top->TreeRight );
        if( NULL != top->TreeRight )
        {
            top->TreeRight->TreeRight = TreeSkew( top->TreeRight->TreeRight );
        }
        top = TreeSplit( top );
        top->TreeRight = TreeSplit( top->TreeRight );
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeRemoveFirst
//
//  Removes the first item in order from the tree that has Item at the top. *pRemovedItem is set to the one that was
//  removed. Returns the item that is now at the top, or NULL if it is now empty.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeRemoveFirst
    (
        JlDictionaryItem*   Item,
        JlDictionaryItem**  pRemovedItem
    )
{
    JlDictionaryItem* top;

    if( NULL == Item->TreeLeft )
    {
        *pRemovedItem = Item;
        top = Item->TreeRight;
    }
    else
    {
        Item->TreeLeft = TreeRemoveFirst( Item->TreeLeft, pRemovedItem );
        top = TreeFixAfterRemove( Item );
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TreeRemove
//
//  Removes the item with KeyName from the tree that has Item at the top. *pRemovedItem is set to the one that was
//  removed, and is not changed if there isn't one. Returns the item that is now at the top, or NULL if it is now
//  empty.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    TreeRemove
    (
        JlDictionaryItem*   Item,
        char const*         KeyName,
        JlDictionaryItem**  pRemovedItem
    )
{
    JlDictionaryItem* top = NULL;

    if( NULL != Item )
    {
        int compare = strcmp( KeyName, Item->KeyName );
        if( compare < 0 )
        {
            Item->TreeLeft = TreeRemove( Item->TreeLeft, KeyName, pRemovedItem );
            top = TreeFixAfterRemove( Item );
        }
        else if( compare > 0 )
        {
            Item->TreeRight = TreeRemove( Item->TreeRight, KeyName, pRemovedItem );
            top = TreeFixAfterRemove( Item );
        }
        else
        {
            *pRemovedItem = Item;
            if( NULL == Item->TreeLeft )
            {
                // This is at the lowest level, so there is at most one item below it.
                top = Item->TreeRight;
            }
            else
            {
                // Replace it with the next item in order. There is always one as it is not at the lowest level.
                JlDictionaryItem* right = TreeRemoveFirst( Item->TreeRight, &top );
                top->TreeLeft = Item->TreeLeft;
                top->TreeRight = right;
                top->TreeLevel = Item->TreeLevel;
                top = TreeFixAfterRemove( top );
            }
        }
    }

    return top;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  FindDictionaryItem
//
//  Returns the item in the dictionary specified by key. Returns NULL if key does not exist in the dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDictionaryItem*
    FindDictionaryItem
    (
        JlDictionary const*     Dictionary,
        char const*             KeyName
    )
{
    JlDictionaryItem* item = Dictionary->TreeRoot;

    while( NULL != item )
    {
        int compare = strcmp( KeyName, item->KeyName );
        if( 0 == compare )
        {
            break;
        }
        item = compare < 0 ? item->TreeLeft : item->TreeRight;
    }

    return item;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  FindAndDetachDictionaryItem
//
//  Returns the object in the dictionary specified by key. Returns NULL if key does not exist in the dictionary.
//  If it is found the object is detached from the dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JlDataObject*
    FindAndDetachDictionaryItem
    (
        JlDictionary*   Dictionary,
        char const*     KeyName
    )
{
    JlDataObject* retObject = NULL;
    JlDictionaryItem* item = NULL;

    Dictionary->TreeRoot = TreeRemove( Dictionary->TreeRoot, KeyName, &item );
    if( NULL != item )
    {
        // Grab the object which we will return
        retObject = item->Object;

        // Now remove from linked list
        if( NULL != item->Prev )
        {
            item->Prev->Next = item->Next;
        }
        else
        {
            // First item in list
            Dictionary->DictionaryHead = item->Next;
        }

        if( NULL != item->Next )
        {
            item->Next->Prev = item->Prev;
        }
        else
        {
            // Was last item in the list
            Dictionary->DictionaryTail = item->Prev;
        }

        // Now free the DictionaryItem Key string
        JlFree( item->KeyName );

        // Now free the DictionaryItem (not the object)
        JlFree( item );
    }

    return retObject;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ConvertStringToDouble
//
//  Converts a string to a double. Numbers in json always have '.' as the decimal point, but strtod uses the one
//  from the current locale. If that is something else then it is swapped in first.
//  Returns JL_STATUS_INVALID_DATA if the string is not a number, or has anything else after it.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    ConvertStringToDouble
    (
        char const*     NumberString,
        double*         pNumber
    )
{
    JL_STATUS jlStatus = JL_STATUS_SUCCESS;
    char const* string = NumberString;
    char* localeString = NULL;
    char const* localePoint = localeconv()->decimal_point;

    if( 0 != strcmp( localePoint, "." ) )
    {
        char const* point = strchr( NumberString, '.' );
        if( NULL != strstr( NumberString, localePoint ) )
        {
            // This would be a number to strtod but it is not one in json.
            jlStatus = JL_STATUS_INVALID_DATA;
        }
        else if( NULL != point )
        {
            // Note the decimal point may be more than one byte long in some locales
            size_t pointIndex = point - NumberString;
            size_t localePointLength = strlen( localePoint );
            localeString = JlAlloc( strlen( NumberString ) + localePointLength + 1 );
            if( NULL != localeString )
            {
                memcpy( localeString, NumberString, pointIndex );
                memcpy( localeString + pointIndex, localePoint, localePointLength );
                strcpy( localeString + pointIndex + localePointLength, point + 1 );
                string = localeString;
            }
            else
            {
                jlStatus = JL_STATUS_OUT_OF_MEMORY;
            }
        }
    }

    if( JL_STATUS_SUCCESS == jlStatus )
    {
        char* endPtr = NULL;
        *pNumber = strtod( string, &endPtr );
        if( endPtr == string  ||  0 != *endPtr )
        {
            jlStatus = JL_STATUS_INVALID_DATA;
        }
    }

    if( NULL != localeString )
    {
        JlFree( localeString );
        localeString = NULL;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  MatchesWord
//
//  Returns true if String is the same as LowerCaseWord, ignoring the case of String. This is used rather than
//  strcasecmp as that depends on the current locale, and in Turkish the letter i does not match I.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    MatchesWord
    (
        char const*     String,
        char const*     LowerCaseWord
    )
{
    size_t i = 0;

    while( 0 != LowerCaseWord[i]  &&  LowerCaseWord[i] == ( String[i] | 0x20 ) )
    {
        i += 1;
    }

    return 0 == LowerCaseWord[i]  &&  0 == String[i];
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SetNumberNegativeZero
//
//  Sets the value of a number object to -0. In json this is an integer, so it is stored as one. An integer can not
//  be a negative zero but a float can be, so this remembers the sign for if it gets used as one.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    SetNumberNegativeZero
    (
        JlDataObject*   NumberObject
    )
{
    JL_STATUS jlStatus = JlSetObjectNumberS64( NumberObject, 0 );

    if( JL_STATUS_SUCCESS == jlStatus )
    {
        NumberObject->Number.IsNegativeZero = true;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SetNumberFromHexString
//
//  Sets the value of a number object from a string that starts with 0x. If IsNegative is true then the number is
//  negative (the sign is not in HexString). Only numbers that are not negative are stored as being hex.
//  Returns JL_STATUS_INVALID_DATA if it has anything that is not a hex digit, or it will not fit in 64 bits.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    SetNumberFromHexString
    (
        JlDataObject*   NumberObject,
        char const*     HexString,
        bool            IsNegative
    )
{
    JL_STATUS jlStatus;
    char* endPtr = NULL;

    errno = 0;
    uint64_t u64 = strtoull( HexString, &endPtr, 16 );

    if( 0 != *endPtr  ||  0 != errno )
    {
        jlStatus = JL_STATUS_INVALID_DATA;
    }
    else if( !IsNegative )
    {
        jlStatus = JlSetObjectNumberHex( NumberObject, u64 );
    }
    else if( 0 == u64 )
    {
        jlStatus = SetNumberNegativeZero( NumberObject );
    }
    else if( u64 <= (uint64_t)INT64_MAX )
    {
        jlStatus = JlSetObjectNumberS64( NumberObject, -(int64_t)u64 );
    }
    else if( u64 == (uint64_t)INT64_MAX + 1 )
    {
        jlStatus = JlSetObjectNumberS64( NumberObject, INT64_MIN );
    }
    else
    {
        // Too large for a signed integer, so it has to be a float. This is the same as for a decimal number.
        jlStatus = JlSetObjectNumberF64( NumberObject, -(double)u64 );
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SetNumberFromDecimalString
//
//  Sets the value of a number object from a string that is a decimal number. It is stored as an integer if it can
//  be, otherwise as a float. Returns JL_STATUS_INVALID_DATA if it is not a number.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
JL_STATUS
    SetNumberFromDecimalString
    (
        JlDataObject*   NumberObject,
        char const*     DecimalString
    )
{
    JL_STATUS jlStatus = JL_STATUS_INVALID_DATA;
    char newString [32] = "";
    uint64_t u64 = 0;
    int64_t s64 = 0;

    if( strcmp( DecimalString, "-0" ) == 0 )
    {
        jlStatus = SetNumberNegativeZero( NumberObject );
    }

    // Try to convert the number as u64 first
    if(     JL_STATUS_SUCCESS != jlStatus
        &&  1 == sscanf( DecimalString, "%"PRIu64"", &u64 ) )
    {
        sprintf( newString, "%"PRIu64"", u64 );
        if( strcmp( DecimalString, newString ) == 0 )
        {
            jlStatus = JlSetObjectNumberU64( NumberObject, u64 );
        }
    }

    // Try to convert the number as a signed 64 bit number
    if(     JL_STATUS_SUCCESS != jlStatus
        &&  1 == sscanf( DecimalString, "%"PRId64"", &s64 ) )
    {
        sprintf( newString, "%"PRId64"", s64 );
        if( strcmp( DecimalString, newString ) == 0 )
        {
            jlStatus = JlSetObjectNumberS64( NumberObject, s64 );
        }
    }

    // Try to convert the number as a float
    if( JL_STATUS_SUCCESS != jlStatus )
    {
        double f64 = 0.0;
        jlStatus = ConvertStringToDouble( DecimalString, &f64 );
        if( JL_STATUS_SUCCESS == jlStatus )
        {
            // Note that 0.0 is a valid number (e.g. "0.0", "-0.0", "0e5") and must not be rejected. However if
            // the number is too large for a double then this is infinity, which is not what was asked for.
            if( !isnan( f64 )  &&  f64 <= DBL_MAX  &&  f64 >= -DBL_MAX )
            {
                jlStatus = JlSetObjectNumberF64( NumberObject, f64 );
            }
            else
            {
                jlStatus = JL_STATUS_INVALID_DATA;
            }
        }
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PUBLIC FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlCreateObject
//
//  Creates a new JlDataObject of the specified type.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlCreateObject
    (
        JL_DATA_TYPE    Type,
        JlDataObject**  pNewObject
    )
{
    return JlCreateObjectWithTag( Type, 0, pNewObject );
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlCreateObjectWithTag
//
//  This creates a new JlDataObject of the specified type and also adds an optional tag value. This is intended
//  to be used to indicate the original character position within the json in order to be able to return a helpful
//  error hint when unmarshalling the data. If no tag is required then use JlCreateObject
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlCreateObjectWithTag
    (
        JL_DATA_TYPE    Type,
        size_t          Tag,
        JlDataObject**  pNewObject
    )
{
    JL_STATUS jlStatus;
    JlDataObject* object = NULL;

    if( NULL != pNewObject )
    {
        *pNewObject = NULL;

        if( IsDataTypeValid( Type ) )
        {
            object = JlNew( JlDataObject );
            if( NULL != object )
            {
                object->Type = Type;
                object->Tag = Tag;
                *pNewObject = object;
                jlStatus = JL_STATUS_SUCCESS;
            }
            else
            {
                jlStatus = JL_STATUS_OUT_OF_MEMORY;
            }
        }
        else
        {
            jlStatus = JL_STATUS_INVALID_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectString
//
//  Sets the value of a string object. If String is NULL then this is a json null, which is not the same as a string
//  that is empty.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectString
    (
        JlDataObject*   StringObject,
        char const*     String
    )
{
    JL_STATUS jlStatus;

    if( NULL != StringObject )
    {
        if( JL_DATA_TYPE_STRING == StringObject->Type )
        {
            char* newString = NULL;
            if( NULL != String )
            {
                newString = JlStrDup( String );
            }

            if( NULL == String || NULL != newString )
            {
                if( NULL != StringObject->String )
                {
                    // Remove existing string
                    JlFree( StringObject->String );
                }

                StringObject->String = newString;
                jlStatus = JL_STATUS_SUCCESS;
            }
            else
            {
                jlStatus = JL_STATUS_OUT_OF_MEMORY;
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectNumberU64
//
//  Sets the value of a number object as a uint64_t
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectNumberU64
    (
        JlDataObject*   NumberObject,
        uint64_t        NumberU64
    )
{
    JL_STATUS jlStatus;

    if( NULL != NumberObject )
    {
        if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            NumberObject->Number.Type = JL_NUM_TYPE_UNSIGNED;
            NumberObject->Number.IsHex = false;
            NumberObject->Number.u64 = NumberU64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectNumberHex
//
//  Sets the value of a number object as a uint64_t and mark it as a hexadecimal number
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectNumberHex
    (
        JlDataObject*   NumberObject,
        uint64_t        NumberU64
    )
{
    JL_STATUS jlStatus;

    if( NULL != NumberObject )
    {
        if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            NumberObject->Number.Type = JL_NUM_TYPE_UNSIGNED;
            NumberObject->Number.IsHex = true;
            NumberObject->Number.u64 = NumberU64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectNumberS64
//
//  Sets the value of a number object as an int64_t
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectNumberS64
    (
        JlDataObject*   NumberObject,
        int64_t         NumberS64
    )
{
    JL_STATUS jlStatus;

    if( NULL != NumberObject )
    {
        if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            NumberObject->Number.Type = JL_NUM_TYPE_SIGNED;
            NumberObject->Number.s64 = NumberS64;
            NumberObject->Number.IsNegativeZero = false;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectNumberF64
//
//  Sets the value of a number object as a double
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectNumberF64
    (
        JlDataObject*   NumberObject,
        double          NumberF64
    )
{
    JL_STATUS jlStatus;

    if( NULL != NumberObject )
    {
        if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            NumberObject->Number.Type = JL_NUM_TYPE_FLOAT;
            NumberObject->Number.f64 = NumberF64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectNumberString
//
//  Sets the value of a number object from a string. The whole string must be a number that is valid in json5
//  (decimal, hex, Infinity, or NaN).
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectNumberString
    (
        JlDataObject*   NumberObject,
        char const*     NumberString
    )
{
    JL_STATUS jlStatus;

    if(     NULL != NumberObject
        &&  NULL != NumberString )
    {
        // Look at what is after the sign to see which type of number it is.
        bool isNegative = '-' == NumberString[0];
        char const* unsignedString = NumberString + ( isNegative || '+' == NumberString[0] ? 1 : 0 );

        if( '0' == unsignedString[0] && ( 'x' == unsignedString[1] || 'X' == unsignedString[1] ) )
        {
            jlStatus = SetNumberFromHexString( NumberObject, unsignedString, isNegative );
        }
        else if( MatchesWord( unsignedString, "infinity" ) || MatchesWord( unsignedString, "inf" ) )
        {
            double a_inf = DBL_MAX * 2.0;
            jlStatus = JlSetObjectNumberF64( NumberObject, isNegative ? -a_inf : a_inf );
        }
        else if( MatchesWord( unsignedString, "nan" ) )
        {
            union
            {
                uint64_t    bits;
                double      f64;
            } a_nan = { 0x7fffffffffffffffULL };      // Set all bits except sign to make a NaN

            jlStatus = JlSetObjectNumberF64( NumberObject, a_nan.f64 );
        }
        else
        {
            jlStatus = SetNumberFromDecimalString( NumberObject, NumberString );
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlSetObjectBool
//
//  Sets the value of a boolean object
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlSetObjectBool
    (
        JlDataObject*   BoolObject,
        bool            BoolValue
    )
{
    JL_STATUS jlStatus;

    if( NULL != BoolObject )
    {
        if( JL_DATA_TYPE_BOOL == BoolObject->Type )
        {
            BoolObject->Boolean = BoolValue ? true : false;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlAttachObjectToListObject
//
//  Adds an object to the end of an existing list object
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlAttachObjectToListObject
    (
        JlDataObject*   ListObject,
        JlDataObject*   NewObject
    )
{
    JL_STATUS jlStatus;

    if(     NULL != ListObject
        &&  NULL != NewObject )
    {
        if( JL_DATA_TYPE_LIST == ListObject->Type )
        {
            // Create list item container for object
            JlListItem* listItem = JlNew( JlListItem );
            if( NULL != listItem )
            {
                listItem->Next = NULL;
                listItem->Object = NewObject;
                listItem->ParentList = &ListObject->List;

                JlLinkedListAddToEnd( ListObject->List.ListHead, ListObject->List.ListTail, listItem );
                ListObject->List.Count += 1;

                jlStatus = JL_STATUS_SUCCESS;
            }
            else
            {
                jlStatus = JL_STATUS_OUT_OF_MEMORY;
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlAttachObjectToDictionaryObject
//
//  Adds an object to an existing dictionary object with specified key. The key must not already exist in the
//  dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlAttachObjectToDictionaryObject
    (
        JlDataObject*   DictionaryObject,
        char const*     KeyName,
        JlDataObject*   NewObject
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != KeyName
        &&  NULL != NewObject )
    {
        if( JL_DATA_TYPE_DICTIONARY == DictionaryObject->Type )
        {
            // Check key does not already exist
            if( NULL == FindDictionaryItem( &DictionaryObject->Dictionary, KeyName ) )
            {
                // Create dictionary item container for object
                JlDictionaryItem* dictionaryItem = JlNew( JlDictionaryItem );
                if( NULL != dictionaryItem )
                {
                    dictionaryItem->Next = NULL;
                    dictionaryItem->Object = NewObject;
                    dictionaryItem->ParentDictionary = &DictionaryObject->Dictionary;
                    dictionaryItem->KeyName = JlStrDup( KeyName );
                    if( NULL != dictionaryItem->KeyName )
                    {
                        JlDictionary* dictionary = &DictionaryObject->Dictionary;
                        dictionaryItem->Prev = dictionary->DictionaryTail;
                        JlLinkedListAddToEnd( dictionary->DictionaryHead, dictionary->DictionaryTail, dictionaryItem );
                        dictionary->TreeRoot = TreeAdd( dictionary->TreeRoot, dictionaryItem );
                        jlStatus = JL_STATUS_SUCCESS;
                    }
                    else
                    {
                        jlStatus = JL_STATUS_OUT_OF_MEMORY;
                        JlFree( dictionaryItem );
                        dictionaryItem = NULL;
                    }
                }
                else
                {
                    jlStatus = JL_STATUS_OUT_OF_MEMORY;
                }
            }
            else
            {
                jlStatus = JL_STATUS_DICTIONARY_ITEM_REPEATED;
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlDetachObjectFromDictionaryObject
//
//  Removes an object from a dictionary object. This does NOT deallocate the object, it is left as a free standing
//  object tree of its own. Use JlFreeObjectTree on the detached object to free it.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlDetachObjectFromDictionaryObject
    (
        JlDataObject*   DictionaryObject,
        char const*     KeyName
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != KeyName )
    {
        if( JL_DATA_TYPE_DICTIONARY == DictionaryObject->Type )
        {
            // Find and detach object
            JlDataObject* object = FindAndDetachDictionaryItem( &DictionaryObject->Dictionary, KeyName );
            if( NULL != object )
            {
                // object is now detached from the dictionary.
                jlStatus = JL_STATUS_SUCCESS;
            }
            else
            {
                jlStatus = JL_STATUS_NOT_FOUND;
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectType
//
//  Returns the object type of an object
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_DATA_TYPE
    JlGetObjectType
    (
        JlDataObject const*   Object
    )
{
    JL_DATA_TYPE retType = JL_DATA_TYPE_NONE;

    if( NULL != Object )
    {
        retType = Object->Type;
    }

    return retType;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectTag
//
//  Returns the object tag if set with JlCreateObjectWithTag
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
size_t
    JlGetObjectTag
    (
        JlDataObject const*   Object
    )
{
    size_t tag = 0;

    if( NULL != Object )
    {
        tag = Object->Tag;
    }

    return tag;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectString
//
//  Gets the string from a String object. This returns the pointer of the internal string and must not be modified.
//  *pString will be NULL if it is a json null.
//  Returns JL_STATUS_WRONG_TYPE if the object is not a string object
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectString
    (
        JlDataObject const* StringObject,
        char const**        pString
    )
{
    JL_STATUS jlStatus;

    if(     NULL != StringObject
        &&  NULL != pString )
    {
        if( JL_DATA_TYPE_STRING == StringObject->Type )
        {
            *pString = StringObject->String;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            *pString = NULL;
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectNumberU64
//
//  Gets the number object as uint64_t. Returns JL_STATUS_WRONG_TYPE if the object is not a number or
//  JL_STATUS_VALUE_OUT_OF_RANGE if it can not be represented as a uint64_t
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectNumberU64
    (
        JlDataObject const* NumberObject,
        uint64_t*           pNumber64
    )
{
    JL_STATUS jlStatus;

    if(     NULL != NumberObject
        &&  NULL != pNumber64 )
    {
        if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_UNSIGNED == NumberObject->Number.Type )
        {
            // Number stored as an unsigned integer. Easy.
            *pNumber64 = NumberObject->Number.u64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_SIGNED == NumberObject->Number.Type
            &&  NumberObject->Number.s64 >= 0 )
        {
            // Number is stored as a signed number but it is not negative so it can be represented in an unsigned
            // 64 bit number
            *pNumber64 = (uint64_t)NumberObject->Number.s64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            // Wrong type of number
            *pNumber64 = 0;
            jlStatus = JL_STATUS_VALUE_OUT_OF_RANGE;
        }
        else
        {
            *pNumber64 = 0;
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectNumberS64
//
//  Gets the number object as int64_t. Returns JL_STATUS_WRONG_TYPE if the object is not a number or
//  JL_STATUS_VALUE_OUT_OF_RANGE if it can not be  represented as a int64_t
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectNumberS64
    (
        JlDataObject const* NumberObject,
        int64_t*            pNumberS64
    )
{
    JL_STATUS jlStatus;

    if(     NULL != NumberObject
        &&  NULL != pNumberS64 )
    {
        if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_SIGNED == NumberObject->Number.Type )
        {
            // Number stored as a signed integer. Easy.
            *pNumberS64 = NumberObject->Number.s64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_UNSIGNED == NumberObject->Number.Type
            &&  NumberObject->Number.u64 <= INT64_MAX )
        {
            // Number is stored as unsigned number but it is smaller than INT64_MAX so it can be represented
            // in a signed 64 bit number
            *pNumberS64 = NumberObject->Number.u64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if( JL_DATA_TYPE_NUMBER == NumberObject->Type )
        {
            // Wrong type of number
            *pNumberS64 = 0;
            jlStatus = JL_STATUS_VALUE_OUT_OF_RANGE;
        }
        else
        {
            *pNumberS64 = 0;
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectNumberF64
//
//  Gets the number object as double. Returns JL_STATUS_WRONG_TYPE if the object is not a number or can not be
//  represented as a double
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectNumberF64
    (
        JlDataObject const* NumberObject,
        double*             pNumberF64
    )
{
    JL_STATUS jlStatus;

    if(     NULL != NumberObject
        &&  NULL != pNumberF64 )
    {
        if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_FLOAT == NumberObject->Number.Type )
        {
            // Number stored as a double. Easy.
            *pNumberF64 = NumberObject->Number.f64;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_UNSIGNED == NumberObject->Number.Type )
        {
            // Convert from uint64_t to double. Precision may be lost.
            *pNumberF64 = (double)(NumberObject->Number.u64);
            jlStatus = JL_STATUS_SUCCESS;
        }
        else if(     JL_DATA_TYPE_NUMBER == NumberObject->Type
            &&  JL_NUM_TYPE_SIGNED == NumberObject->Number.Type )
        {
            // Convert from int64_t to double. Precision may be lost.
            *pNumberF64 = NumberObject->Number.IsNegativeZero ? -0.0 : (double)(NumberObject->Number.s64);
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            *pNumberF64 = 0.0;
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectBool
//
//  Gets the boolean object. Returns JL_STATUS_WRONG_TYPE if object is not a bool
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectBool
    (
        JlDataObject const* BoolObject,
        bool*               pBoolValue
    )
{
    JL_STATUS jlStatus;

    if(     NULL != BoolObject
        &&  NULL != pBoolValue )
    {
        if( JL_DATA_TYPE_BOOL == BoolObject->Type )
        {
            *pBoolValue = BoolObject->Boolean;
            jlStatus = JL_STATUS_SUCCESS;
        }
        else
        {
            *pBoolValue = false;
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectNumberType
//
//  Returns the JL_NUM_TYPE of the object. If the object is not a number or not valid then this will
//  return JL_NUM_TYPE_NONE
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_NUM_TYPE
    JlGetObjectNumberType
    (
        JlDataObject const*     NumberObject
    )
{
    JL_NUM_TYPE returnType = JL_NUM_TYPE_NONE;

    if(     NULL != NumberObject
        &&  JL_DATA_TYPE_NUMBER == NumberObject->Type )
    {
        returnType = NumberObject->Number.Type;
    }

    return returnType;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlIsObjectNumberHex
//
//  Returns true if the object is a number and is set as hex, otherwise false.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
bool
    JlIsObjectNumberHex
    (
        JlDataObject const*     NumberObject
    )
{
    bool isHex = false;

    if(     NULL != NumberObject
        &&  JL_DATA_TYPE_NUMBER == NumberObject->Type
        &&  JL_NUM_TYPE_UNSIGNED == NumberObject->Number.Type )
    {
        isHex = NumberObject->Number.IsHex;
    }

    return isHex;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectListNextItem
//
//  Gets the next object in the list object.
//  To get the first item in the list *pEnumerator must be NULL. To get the next item in the list pass the value
//  of *pEnumerator that was returned from previous call. The value of *pEnumerator is opaque and must not be used
//  for any other purpose.
//  The function returns the next data object in the list until there are no more, then it will return
//  JL_STATUS_END_OF_DATA.
//  If ListObject is not a list object or pEnumerator is not valid then this function will return JL_STATUS_WRONG_TYPE
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectListNextItem
    (
        JlDataObject const*     ListObject,
        JlDataObject**          pNextObject,
        JlListItem**            pEnumerator
    )
{
    JL_STATUS jlStatus;

    if(     NULL != ListObject
        &&  NULL != pNextObject
        &&  NULL != pEnumerator )
    {
        if(     JL_DATA_TYPE_LIST == ListObject->Type
            &&  ( NULL == *pEnumerator  || (*pEnumerator)->ParentList == &ListObject->List ) )
        {
            if( NULL == *pEnumerator )
            {
                *pEnumerator = ListObject->List.ListHead;
                if( NULL != ListObject->List.ListHead )
                {
                    *pNextObject = ListObject->List.ListHead->Object;
                    jlStatus = JL_STATUS_SUCCESS;
                }
                else
                {
                    *pNextObject = NULL;
                    jlStatus = JL_STATUS_END_OF_DATA;
                }
            }
            else
            {
                *pEnumerator = (*pEnumerator)->Next;
                if( NULL != *pEnumerator )
                {
                    *pNextObject = (*pEnumerator)->Object;
                    jlStatus = JL_STATUS_SUCCESS;
                }
                else
                {
                    *pNextObject = NULL;
                    jlStatus = JL_STATUS_END_OF_DATA;
                }
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectDictionaryNextItem
//
//  Gets the next object in the dictionary object.
//  To get the first item in the dictionary *pEnumerator must be NULL. To get the next item in the list pass the value
//  of *pEnumerator that was returned from previous call. The value of *pEnumerator is opaque and must not be used
//  for any other purpose.
//  *pKeyName will be set to the Key of the dictionary associated with the object. This is a pointer to a string
//  within the DictionaryObject and must not be modified.
//  The function returns the next data object in the list until there are no more, then it will return
//  JL_STATUS_END_OF_DATA.
//  If DictionaryObject is not a dictionary object or pEnumerator is not valid then this function will return
//  JL_STATUS_WRONG_TYPE
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectDictionaryNextItem
    (
        JlDataObject const*       DictionaryObject,
        JlDataObject**            pNextObject,
        char const**              pKeyName,
        JlDictionaryItem**        pEnumerator
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != pNextObject
        &&  NULL != pKeyName
        &&  NULL != pEnumerator )
    {
        if(     JL_DATA_TYPE_DICTIONARY == DictionaryObject->Type
            &&  ( NULL == *pEnumerator  || (*pEnumerator)->ParentDictionary == &DictionaryObject->Dictionary ) )
        {
            if( NULL == *pEnumerator )
            {
                // Get first item
                *pEnumerator = DictionaryObject->Dictionary.DictionaryHead;
                if( NULL != DictionaryObject->Dictionary.DictionaryHead )
                {
                    *pNextObject = DictionaryObject->Dictionary.DictionaryHead->Object;
                    *pKeyName    = DictionaryObject->Dictionary.DictionaryHead->KeyName;
                    jlStatus = JL_STATUS_SUCCESS;
                }
                else
                {
                    // Empty dictionary
                    *pNextObject = NULL;
                    *pKeyName = NULL;
                    jlStatus = JL_STATUS_END_OF_DATA;
                }
            }
            else
            {
                // Move enumerator to next item.
                *pEnumerator = (*pEnumerator)->Next;
                if( NULL != *pEnumerator )
                {
                    *pNextObject = (*pEnumerator)->Object;
                    *pKeyName    = (*pEnumerator)->KeyName;
                    jlStatus = JL_STATUS_SUCCESS;
                }
                else
                {
                    *pNextObject = NULL;
                    *pKeyName    = NULL;
                    jlStatus = JL_STATUS_END_OF_DATA;
                }
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetObjectFromDictionaryByKey
//
//  Gets an object from a dictionary based on key name.
//  Returns JL_STATUS_NOT_FOUND if the key does not exist in the dictionary.
//  Returns JL_STATUS_WRONG_TYPE if DictionaryObject is not a dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetObjectFromDictionaryByKey
    (
        JlDataObject const*         DictionaryObject,
        char const*                 KeyName,
        JlDataObject**              pObject
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != KeyName
        &&  NULL != pObject )
    {
        *pObject = NULL;

        if( JL_DATA_TYPE_DICTIONARY == DictionaryObject->Type )
        {
            JlDictionaryItem* item = FindDictionaryItem( &DictionaryObject->Dictionary, KeyName );
            if( NULL != item )
            {
                *pObject = item->Object;
                jlStatus = JL_STATUS_SUCCESS;
            }
            else
            {
                jlStatus = JL_STATUS_NOT_FOUND;
            }
        }
        else
        {
            jlStatus = JL_STATUS_WRONG_TYPE;
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetStringFromDictionaryByKey
//
//  Gets an string from a dictionary based on key name.
//  Returns JL_STATUS_NOT_FOUND if the key does not exist in the dictionary.
//  Returns JL_STATUS_WRONG_TYPE if the key exists but is not a string type.
//  This returns a pointer into DictionaryObject and must not be modified
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetStringFromDictionaryByKey
    (
        JlDataObject const*         DictionaryObject,
        char const*                 KeyName,
        char const**                pString
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != KeyName
        &&  NULL != pString )
    {
        *pString = NULL;

        JlDataObject* object = NULL;
        jlStatus = JlGetObjectFromDictionaryByKey( DictionaryObject, KeyName, &object );
        if( JL_STATUS_SUCCESS == jlStatus )
        {
            char const* stringPtr = NULL;
            jlStatus = JlGetObjectString( object, &stringPtr );
            if( JL_STATUS_SUCCESS == jlStatus )
            {
                *pString = stringPtr;
            }
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetListCount
//
//  Gets the count of elements in a list object. Returns 0 if the object is not a list type
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
uint32_t
    JlGetListCount
    (
        JlDataObject const*         ListObject
    )
{
    uint32_t count = 0;

    if( NULL != ListObject )
    {
        if( JL_DATA_TYPE_LIST == ListObject->Type )
        {
            count = ListObject->List.Count;
        }
        // else: Not a list
    } // else: Invalid parameter

    return count;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlGetListFromDictionaryByKey
//
//  Gets a list object from a dictionary based on key name.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlGetListFromDictionaryByKey
    (
        JlDataObject const*         DictionaryObject,
        char const*                 KeyName,
        JlDataObject**              pListObject
    )
{
    JL_STATUS jlStatus;

    if(     NULL != DictionaryObject
        &&  NULL != KeyName
        &&  NULL != pListObject )
    {
        *pListObject = NULL;

        JlDataObject* object = NULL;
        jlStatus = JlGetObjectFromDictionaryByKey( DictionaryObject, KeyName, &object );
        if( JL_STATUS_SUCCESS == jlStatus )
        {
            if( JL_DATA_TYPE_LIST == object->Type )
            {
                *pListObject = object;
            }
            else
            {
                jlStatus = JL_STATUS_WRONG_TYPE;
            }
        }
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JlFreeObjectTree
//
//  Frees an object and all items below it (if it is a dictionary or list)
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
JL_STATUS
    JlFreeObjectTree
    (
        JlDataObject**              pRootObject
    )
{
    JL_STATUS jlStatus;
    JL_DATA_TYPE objectType = JL_DATA_TYPE_NONE;

    if(     NULL != pRootObject
        &&  NULL != *pRootObject )
    {
        JlDataObject* object = *pRootObject;

        objectType = JlGetObjectType( object );
        switch( objectType )
        {
        case JL_DATA_TYPE_STRING:
            if( NULL != object->String )
            {
                JlFree( object->String );
                object->String = NULL;
            }
            jlStatus = JL_STATUS_SUCCESS;
            break;
        case JL_DATA_TYPE_NUMBER:
        case JL_DATA_TYPE_BOOL:
            jlStatus = JL_STATUS_SUCCESS;
            break;
        case JL_DATA_TYPE_DICTIONARY:
        {
            JlDictionaryItem* prevDictionaryItem = NULL;
            jlStatus = JL_STATUS_SUCCESS;
            for( JlDictionaryItem* dictionaryItem=object->Dictionary.DictionaryHead; dictionaryItem!=NULL; dictionaryItem=dictionaryItem->Next )
            {
                if( NULL != prevDictionaryItem )
                {
                    JlFree( prevDictionaryItem );
                    prevDictionaryItem = NULL;
                }
                JlFree( dictionaryItem->KeyName );
                dictionaryItem->KeyName = NULL;
                jlStatus = JlFreeObjectTree( &dictionaryItem->Object );
                prevDictionaryItem = dictionaryItem;
                if( JL_STATUS_SUCCESS != jlStatus )
                {
                    break;
                }
            }
            if( NULL != prevDictionaryItem )
            {
                JlFree( prevDictionaryItem );
                prevDictionaryItem = NULL;
            }
            break;
        }
        case JL_DATA_TYPE_LIST:
        {
            JlListItem* prevListItem = NULL;
            jlStatus = JL_STATUS_SUCCESS;
            for( JlListItem* listItem=object->List.ListHead; listItem!=NULL; listItem=listItem->Next )
            {
                if( NULL != prevListItem )
                {
                    JlFree( prevListItem );
                    prevListItem = NULL;
                }
                jlStatus = JlFreeObjectTree( &listItem->Object );
                listItem->Object = NULL;
                prevListItem = listItem;
                if( JL_STATUS_SUCCESS != jlStatus )
                {
                    break;
                }
            }
            if( NULL != prevListItem )
            {
                JlFree( prevListItem );
                prevListItem = NULL;
            }
            break;
        }
        default:
            jlStatus = JL_STATUS_CORRUPT_MEMORY;
            break;
        }

        // Now free the object container
        JlFree( object );
        object = NULL;
        *pRootObject = NULL;
    }
    else
    {
        jlStatus = JL_STATUS_INVALID_PARAMETER;
    }

    return jlStatus;
}
