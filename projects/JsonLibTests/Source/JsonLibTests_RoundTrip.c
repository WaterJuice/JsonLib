////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JsonLibTests
//
//  Unit tests for JsonLib - RoundTrip
//  Tests json round tripping through the parser and writer
//
//  This is free and unencumbered software released into the public domain - November 2019 waterjuice.org
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IMPORTS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <stdio.h>
#include <stdlib.h>
#include <float.h>
#include <locale.h>
#include <math.h>
#include "JsonLib.h"
#include "JsonLibTests.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SETTINGS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#ifdef _MSC_VER
    #pragma warning( disable : 4221 )
    #pragma warning( disable : 4204 )
#endif

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  MACROS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define NumElements( Array )    ( sizeof(Array) / sizeof((Array)[0]) )

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TEST FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestParseJson1AndOutput
//
//  Tests parsing json with JlParseJson and outputting it back with JlOutputJson
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestParseJson1AndOutput
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;
    JlDataObject* objectTree = NULL;
    char* outputJson = NULL;
    size_t errorPos = 0;

    const char inputJson[] =
        "{ \"Key1\": \"Value1\", \"Key2\" : \"Value2\", \"Key3\":[1,2,3 ,4 , 5  ,6,7],\n"
        "  \"Key4\" : { \"SubKey1\" : true, \"SubKey2\":false, \"SubKey3\":null }, \n"
        "  \"Key5\":{ \"a\":1000, \"b\":2000.5, \"c\":-3000, \"d\":-4e123 },\n"
        "  \"Key6\":{ \"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0}], \"b\":{\"c\":1,\"d\":2} } }\n";

    // Parse as Json1
    JL_ASSERT_SUCCESS( JlParseJsonEx( inputJson, false, &objectTree, &errorPos ) );
    if( NULL == objectTree ) { return TestReturn; }

    // Output as Json1, no formatting
    JL_ASSERT_SUCCESS( JlOutputJson( objectTree, false, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\"Key1\":\"Value1\",\"Key2\":\"Value2\",\"Key3\":[1,2,3,4,5,6,7],"
        "\"Key4\":{\"SubKey1\":true,\"SubKey2\":false,\"SubKey3\":null},"
        "\"Key5\":{\"a\":1000,\"b\":2000.5,\"c\":-3000,\"d\":-4e+123},"
        "\"Key6\":{\"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0}],\"b\":{\"c\":1,\"d\":2}}}" ) == 0 );

    JL_ASSERT_SUCCESS( JlFreeObjectTree( &objectTree ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Parse as Json5
    JL_ASSERT_SUCCESS( JlParseJsonEx( inputJson, true, &objectTree, &errorPos ) );
    if( NULL == objectTree ) { return TestReturn; }

    // Output as Json1, no formatting
    JL_ASSERT_SUCCESS( JlOutputJson( objectTree, false, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\"Key1\":\"Value1\",\"Key2\":\"Value2\",\"Key3\":[1,2,3,4,5,6,7],"
        "\"Key4\":{\"SubKey1\":true,\"SubKey2\":false,\"SubKey3\":null},"
        "\"Key5\":{\"a\":1000,\"b\":2000.5,\"c\":-3000,\"d\":-4e+123},"
        "\"Key6\":{\"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0}],\"b\":{\"c\":1,\"d\":2}}}" ) == 0 );

    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json1, with indenting formatting
    JL_ASSERT_SUCCESS( JlOutputJson( objectTree, true, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\n"
        "    \"Key1\": \"Value1\",\n"
        "    \"Key2\": \"Value2\",\n"
        "    \"Key3\": [\n"
        "        1,\n"
        "        2,\n"
        "        3,\n"
        "        4,\n"
        "        5,\n"
        "        6,\n"
        "        7\n"
        "    ],\n"
        "    \"Key4\": {\n"
        "        \"SubKey1\": true,\n"
        "        \"SubKey2\": false,\n"
        "        \"SubKey3\": null\n"
        "    },\n"
        "    \"Key5\": {\n"
        "        \"a\": 1000,\n"
        "        \"b\": 2000.5,\n"
        "        \"c\": -3000,\n"
        "        \"d\": -4e+123\n"
        "    },\n"
        "    \"Key6\": {\n"
        "        \"a\": [\n"
        "            \"aa\",\n"
        "            \"bb\",\n"
        "            true,\n"
        "            false,\n"
        "            1,\n"
        "            2,\n"
        "            3,\n"
        "            4,\n"
        "            -5,\n"
        "            null,\n"
        "            \"\",\n"
        "            {\n"
        "                \"a\": 0\n"
        "            }\n"
        "        ],\n"
        "        \"b\": {\n"
        "            \"c\": 1,\n"
        "            \"d\": 2\n"
        "        }\n"
        "    }\n"
        "}\n" ) == 0 );

    JL_ASSERT_SUCCESS( JlFreeObjectTree( &objectTree ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    return TestReturn;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestParseJson5AndOutput
//
//  Tests parsing json 5 with JlParseJson and outputting it back with JlOutputJson
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestParseJson5AndOutput
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;
    JlDataObject* objectTree = NULL;
    char* outputJson = NULL;
    size_t errorPos = 0;

    const char inputJson[] =
        "{ 'Key1': \"Value1\", Key2 : 'Value2', Key3:[0x1,2,3 ,4 , 0x5  ,6,7],\n"
        "  'Key 4' : { SubKey1 : true, SubKey2:false, SubKey3:null }, \n"
        "  Key5:{ a:0x1000, b:2000.5, c:-3000, d:-4e123 },\n"
        "  '0Key6':{ a:[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{a:0}], b:{c:1,d:2} } }\n";

    // Parse as Json5
    JL_ASSERT_SUCCESS( JlParseJsonEx( inputJson, true, &objectTree, &errorPos ) );
    if( NULL == objectTree ) { return TestReturn; }

    // Output as Json1, no formatting
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_NONE, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\"Key1\":\"Value1\",\"Key2\":\"Value2\",\"Key3\":[1,2,3,4,5,6,7],"
        "\"Key 4\":{\"SubKey1\":true,\"SubKey2\":false,\"SubKey3\":null},"
        "\"Key5\":{\"a\":4096,\"b\":2000.5,\"c\":-3000,\"d\":-4e+123},"
        "\"0Key6\":{\"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0}],\"b\":{\"c\":1,\"d\":2}}}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json5, Allow bare keywords
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{Key1:\"Value1\",Key2:\"Value2\",Key3:[1,2,3,4,5,6,7],"
        "\"Key 4\":{SubKey1:true,SubKey2:false,SubKey3:null},"
        "Key5:{a:4096,b:2000.5,c:-3000,d:-4e+123},"
        "\"0Key6\":{a:[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{a:0}],b:{c:1,d:2}}}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json5, use single quotes instead of double
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{'Key1':'Value1','Key2':'Value2','Key3':[1,2,3,4,5,6,7],"
        "'Key 4':{'SubKey1':true,'SubKey2':false,'SubKey3':null},"
        "'Key5':{'a':4096,'b':2000.5,'c':-3000,'d':-4e+123},"
        "'0Key6':{'a':['aa','bb',true,false,1,2,3,4,-5,null,'',{'a':0}],'b':{'c':1,'d':2}}}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json5, Allow bare keywords and single quotes instead of double
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS|JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{Key1:'Value1',Key2:'Value2',Key3:[1,2,3,4,5,6,7],"
        "'Key 4':{SubKey1:true,SubKey2:false,SubKey3:null},"
        "Key5:{a:4096,b:2000.5,c:-3000,d:-4e+123},"
        "'0Key6':{a:['aa','bb',true,false,1,2,3,4,-5,null,'',{a:0}],b:{c:1,d:2}}}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json5, add trailing commas
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_J5_TRAILING_COMMAS, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\"Key1\":\"Value1\",\"Key2\":\"Value2\",\"Key3\":[1,2,3,4,5,6,7,],"
        "\"Key 4\":{\"SubKey1\":true,\"SubKey2\":false,\"SubKey3\":null,},"
        "\"Key5\":{\"a\":4096,\"b\":2000.5,\"c\":-3000,\"d\":-4e+123,},"
        "\"0Key6\":{\"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0,},],\"b\":{\"c\":1,\"d\":2,},},}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output as Json5, allow hex
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, JL_OUTPUT_FLAGS_J5_ALLOW_HEX, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
        "{\"Key1\":\"Value1\",\"Key2\":\"Value2\",\"Key3\":[0x01,2,3,4,0x05,6,7],"
        "\"Key 4\":{\"SubKey1\":true,\"SubKey2\":false,\"SubKey3\":null},"
        "\"Key5\":{\"a\":0x1000,\"b\":2000.5,\"c\":-3000,\"d\":-4e+123},"
        "\"0Key6\":{\"a\":[\"aa\",\"bb\",true,false,1,2,3,4,-5,null,\"\",{\"a\":0}],\"b\":{\"c\":1,\"d\":2}}}" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    // Output with all options set!
    JL_OUTPUT_FLAGS allFlags =  JL_OUTPUT_FLAGS_INDENT | JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS | JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES
        | JL_OUTPUT_FLAGS_J5_TRAILING_COMMAS | JL_OUTPUT_FLAGS_J5_ALLOW_HEX;
    JL_ASSERT_SUCCESS( JlOutputJsonEx( objectTree, allFlags, &outputJson ) );
    JL_ASSERT( strcmp( outputJson,
    "{\n"
    "    Key1: 'Value1',\n"
    "    Key2: 'Value2',\n"
    "    Key3: [\n"
    "        0x01,\n"
    "        2,\n"
    "        3,\n"
    "        4,\n"
    "        0x05,\n"
    "        6,\n"
    "        7,\n"
    "    ],\n"
    "    'Key 4': {\n"
    "        SubKey1: true,\n"
    "        SubKey2: false,\n"
    "        SubKey3: null,\n"
    "    },\n"
    "    Key5: {\n"
    "        a: 0x1000,\n"
    "        b: 2000.5,\n"
    "        c: -3000,\n"
    "        d: -4e+123,\n"
    "    },\n"
    "    '0Key6': {\n"
    "        a: [\n"
    "            'aa',\n"
    "            'bb',\n"
    "            true,\n"
    "            false,\n"
    "            1,\n"
    "            2,\n"
    "            3,\n"
    "            4,\n"
    "            -5,\n"
    "            null,\n"
    "            '',\n"
    "            {\n"
    "                a: 0,\n"
    "            },\n"
    "        ],\n"
    "        b: {\n"
    "            c: 1,\n"
    "            d: 2,\n"
    "        },\n"
    "    },\n"
    "}\n" ) == 0 );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &outputJson ) );

    JL_ASSERT_SUCCESS( JlFreeObjectTree( &objectTree ) );
    return TestReturn;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  Types
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef struct
{
    uint64_t    u64;
    uint32_t    u32;
    uint16_t    u16;
    uint8_t     u8;
    int64_t     s64;
    int32_t     s32;
    int16_t     s16;
    int8_t      s8;
    float       f32;
    double      f64;
    uint64_t    hex64;
    uint32_t    hex32;
    char*       string;
    char        fixedString[10];
    bool        b1;
    bool        b2;
    uint8_t     fixedBin [16];
    uint8_t*    varBin;
    uint32_t    varBinSize;
} SubStructType;

typedef struct
{
    SubStructType   subStruct;
    SubStructType   subStructArray[4];
    size_t          subStructArrayCount;
} StructType;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  CompareSubStructType
//
//  Compares two SubStructType vars. Returns true if they are same, false if different
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    CompareSubStructType
    (
        SubStructType const*       subStruct1,
        SubStructType const*       subStruct2
    )
{
    bool same = true;

    do
    {
        if( subStruct1->u64 != subStruct2->u64 ) { same = false; break; }
        if( subStruct1->u32 != subStruct2->u32 ) { same = false; break; }
        if( subStruct1->u16 != subStruct2->u16 ) { same = false; break; }
        if( subStruct1->u8 != subStruct2->u8 ) { same = false; break; }
        if( subStruct1->s64 != subStruct2->s64 ) { same = false; break; }
        if( subStruct1->s32 != subStruct2->s32 ) { same = false; break; }
        if( subStruct1->s16 != subStruct2->s16 ) { same = false; break; }
        if( subStruct1->s8 != subStruct2->s8 ) { same = false; break; }
        if( subStruct1->f32 != subStruct2->f32 ) { same = false; break; }
        if( subStruct1->f64 != subStruct2->f64 ) { same = false; break; }
        if( subStruct1->hex64 != subStruct2->hex64 ) { same = false; break; }
        if( subStruct1->hex32 != subStruct2->hex32 ) { same = false; break; }
        if( NULL == subStruct1->string )
        {
            if( NULL != subStruct2->string ) { same = false; break; }
        }
        else
        {
            if( strcmp( subStruct1->string, subStruct2->string ) != 0 ) { same = false; break; }
        }
        if( strcmp( subStruct1->fixedString, subStruct2->fixedString ) != 0 ) { same = false; break; }
        if( subStruct1->b1 != subStruct2->b1 ) { same = false; break; }
        if( subStruct1->b2 != subStruct2->b2 ) { same = false; break; }
        if( memcmp( subStruct1->fixedBin, subStruct2->fixedBin, sizeof(subStruct1->fixedBin) ) != 0 ) { same = false; break; }
        if( subStruct1->varBinSize != subStruct2->varBinSize ) { same = false; break; }
        if( memcmp( subStruct1->varBin, subStruct2->varBin, subStruct1->varBinSize ) != 0 ) { same = false; break; }
    } while( 0 );

    return same;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  CompareStructType
//
//  Compares two StructType vars. Returns true if they are same, false if different
///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    CompareStructType
    (
        StructType const*       struct1,
        StructType const*       struct2
    )
{
    bool same = true;

    if( !CompareSubStructType( &struct1->subStruct, &struct2->subStruct ) ) { same = false; }
    if( struct1->subStructArrayCount != struct2->subStructArrayCount ) { same = false; }
    if( struct1->subStructArrayCount == struct2->subStructArrayCount )
    {
        for( size_t i=0; i<struct1->subStructArrayCount; i++ )
        {
            if( !CompareSubStructType( &struct1->subStructArray[i], &struct2->subStructArray[i] ) ) { same = false; break; }
        }
    }

    return same;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestMarshallUnmarshall
//
//  Tests marshalling a struct into json and then unmarshalling it back to a struct and verifying data is
//  preserved.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestMarshallUnmarshall
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    JlMarshallElement marshalSubStructType[] =
    {
        JlMarshallUnsigned( SubStructType, u64, "u64" ),
        JlMarshallUnsigned( SubStructType, u32, "u32" ),
        JlMarshallUnsigned( SubStructType, u16, "u16" ),
        JlMarshallUnsigned( SubStructType, u8, "u8" ),
        JlMarshallSigned( SubStructType, s64, "s64" ),
        JlMarshallSigned( SubStructType, s32, "s32" ),
        JlMarshallSigned( SubStructType, s16, "s16" ),
        JlMarshallSigned( SubStructType, s8, "s8" ),
        JlMarshallFloat( SubStructType, f32, "f32" ),
        JlMarshallFloat( SubStructType, f64, "f64" ),
        JlMarshallUnsignedHex( SubStructType, hex64, "hex64" ),
        JlMarshallUnsignedHex( SubStructType, hex32, "hex32" ),
        JlMarshallString( SubStructType, string, "string" ),
        JlMarshallStringFixed( SubStructType, fixedString, "fixedString" ),
        JlMarshallBool( SubStructType, b1, "b1" ),
        JlMarshallBool( SubStructType, b2, "b2" ),
        JlMarshallBinaryFixed( SubStructType, fixedBin, "fixedBin" ),
        JlMarshallBinary( SubStructType, varBin, varBinSize, "varBin" ),
    };

    JlMarshallElement marshalStructType[] =
    {
        JlMarshallStruct( StructType, subStruct, "subStruct", marshalSubStructType, NumElements(marshalSubStructType) ),
        JlMarshallStructFixedArray( StructType, subStructArray, subStructArrayCount, "subStructArray", SubStructType, marshalSubStructType, NumElements(marshalSubStructType) ),
    };

    // Create structure full of data
    StructType theStruct = {{0}};

    theStruct.subStruct.u8 = 12;
    theStruct.subStruct.u16 = 1233;
    theStruct.subStruct.u32 = 54545613;
    theStruct.subStruct.u64 = 3455545654545613;
    theStruct.subStruct.s8 = 22;
    theStruct.subStruct.s16 = -2233;
    theStruct.subStruct.s32 = -654545613;
    theStruct.subStruct.s64 = 8455545654545613;
    theStruct.subStruct.f32 = 100.5;
    theStruct.subStruct.f64 = 21234.5;
    theStruct.subStruct.hex32 = 0x12345678;
    theStruct.subStruct.hex64 = 0x1122334455667788ULL;
    theStruct.subStruct.string = "This is a string to test";
    strcpy( theStruct.subStruct.fixedString, "smallstr" );
    theStruct.subStruct.b1 = true;
    theStruct.subStruct.b2 = false;
    strcpy( (char*)theStruct.subStruct.fixedBin, "X123456" );
    theStruct.subStruct.varBin = (uint8_t*) "12345678901234567890";
    theStruct.subStruct.varBinSize = 20;

    theStruct.subStructArrayCount = 2;

    theStruct.subStructArray[0].u8 = 17;
    theStruct.subStructArray[0].u16 = 878;
    theStruct.subStructArray[0].u32 = 2344613;
    theStruct.subStructArray[0].u64 = 999123;
    theStruct.subStructArray[0].s8 = -5;
    theStruct.subStructArray[0].s16 = -33;
    theStruct.subStructArray[0].s32 = -789545613;
    theStruct.subStructArray[0].s64 = 1234565654545613;
    theStruct.subStructArray[0].f32 = 200.5;
    theStruct.subStructArray[0].f64 = 61234.5;
    theStruct.subStructArray[0].hex32 = 0xA2345678;
    theStruct.subStructArray[0].hex64 = 0xA122334455667788;
    theStruct.subStructArray[0].string = "Also a string TEST";
    strcpy( theStruct.subStructArray[0].fixedString, "tiny" );
    theStruct.subStructArray[0].b1 = true;
    theStruct.subStructArray[0].b2 = false;
    strcpy( (char*)theStruct.subStructArray[0].fixedBin, "ABCDEF" );
    theStruct.subStructArray[0].varBin = (uint8_t*) "AAAAAAAAAA";
    theStruct.subStructArray[0].varBinSize = 10;

    theStruct.subStructArray[1].u8 = 87;
    theStruct.subStructArray[1].u16 = 7678;
    theStruct.subStructArray[1].u32 = 9944613;
    theStruct.subStructArray[1].u64 = 65499123;
    theStruct.subStructArray[1].s8 = -9;
    theStruct.subStructArray[1].s16 = -1233;
    theStruct.subStructArray[1].s32 = -613;
    theStruct.subStructArray[1].s64 = -1234567;
    theStruct.subStructArray[1].f32 = 40000.5;
    theStruct.subStructArray[1].f64 = 6231234.5;
    theStruct.subStructArray[1].hex32 = 0xB234B678;
    theStruct.subStructArray[1].hex64 = 0xB12B33B45B66B788;
    theStruct.subStructArray[1].string = "StringString STRING STRING \"String\"String 'String' String // String";
    strcpy( theStruct.subStructArray[1].fixedString, ":-)" );
    theStruct.subStructArray[1].b1 = true;
    theStruct.subStructArray[1].b2 = false;
    strcpy( (char*)theStruct.subStructArray[1].fixedBin, "......" );
    theStruct.subStructArray[1].varBin = (uint8_t*) "abcdeabcdeabcdeabcdeabcdeabcde";
    theStruct.subStructArray[1].varBinSize = 30;

    // Now marshall and unmarshall via json1 with indent formatting
    char* jsonString = NULL;
    JL_ASSERT_SUCCESS( JlStructToJsonEx(
        &theStruct, marshalStructType, NumElements(marshalStructType), JL_OUTPUT_FLAGS_INDENT, &jsonString ) );
    JL_ASSERT_NOT_NULL( jsonString );

    StructType newStruct = {{0}};
    JL_ASSERT_SUCCESS( JlJsonToStruct(
        jsonString, marshalStructType, NumElements(marshalStructType), &newStruct, NULL ) );
    JL_ASSERT( CompareStructType( &theStruct, &newStruct ) );

    JL_ASSERT_SUCCESS( JlUnmarshallFreeStructAllocs( marshalStructType, NumElements(marshalStructType), &newStruct ) );
    JlFree( jsonString );

    // Now marshall and unmarshall via json5 with indent formatting
    JL_ASSERT_SUCCESS( JlStructToJsonEx(
        &theStruct, marshalStructType, NumElements(marshalStructType), JL_OUTPUT_FLAGS_JSON5 | JL_OUTPUT_FLAGS_INDENT, &jsonString ) );
    JL_ASSERT_NOT_NULL( jsonString );

    memset( &newStruct, 0, sizeof(newStruct) );
    JL_ASSERT_SUCCESS( JlJsonToStruct(
        jsonString, marshalStructType, NumElements(marshalStructType), &newStruct, NULL ) );
    JL_ASSERT( CompareStructType( &theStruct, &newStruct ) );

    JL_ASSERT_SUCCESS( JlUnmarshallFreeStructAllocs( marshalStructType, NumElements(marshalStructType), &newStruct ) );
    JlFree( jsonString );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  VerifyParseAndOutput
//
//  Parses Json, and verifies that writing it back out with OutputFlags gives ExpectedOutput.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    VerifyParseAndOutput
    (
        bool                IsJson5,
        char const*         Json,
        JL_OUTPUT_FLAGS     OutputFlags,
        char const*         ExpectedOutput
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;
    JlDataObject* object = NULL;
    char* output = NULL;

    JL_ASSERT_SUCCESS( JlParseJsonEx( Json, IsJson5, &object, NULL ) );
    if( NULL != object )
    {
        JL_ASSERT_SUCCESS( JlOutputJsonEx( object, OutputFlags, &output ) );
        if( NULL != output )
        {
            JL_ASSERT( 0 == strcmp( output, ExpectedOutput ) );
            JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );
        }
        JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );
    }

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestRawUtf8
//
//  Regression: characters that were not escaped were rejected where char is signed, so the library could not read
//  back its own default output. Tests characters that are 2, 3, and 4 bytes long, as values and as keys.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestRawUtf8
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    char const* const values = "[\"caf\xC3\xA9\",\"\xE2\x82\xAC\",\"\xF0\x9F\x98\x81\"]";
    char const* const keys = "{\"caf\xC3\xA9\":1,\"\xE2\x82\xAC\":2,\"\xF0\x9F\x98\x81\":3}";

    for( int i=0; i<2; i++ )
    {
        bool isJson5 = ( 1 == i );
        JL_ASSERT_SUCCESS( VerifyParseAndOutput( isJson5, values, JL_OUTPUT_FLAGS_NONE, values ) );
        JL_ASSERT_SUCCESS( VerifyParseAndOutput( isJson5, keys, JL_OUTPUT_FLAGS_NONE, keys ) );
    }

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestKeyEscaping
//
//  Regression: the key names in dictionaries were output without being escaped, so a key with a quote in it gave
//  invalid json, or added extra items to the dictionary.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestKeyEscaping
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    // Keys containing characters that must be escaped. The second one used to be output as three separate items.
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"a\\\"b\":1}", JL_OUTPUT_FLAGS_NONE, "{\"a\\\"b\":1}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"x\\\":1,\\\"admin\\\":true,\\\"y\":1}", JL_OUTPUT_FLAGS_NONE, "{\"x\\\":1,\\\"admin\\\":true,\\\"y\":1}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"a\\nb\\\\c\\u0001\":1}", JL_OUTPUT_FLAGS_NONE, "{\"a\\nb\\\\c\\u0001\":1}" ) );

    // Keys follow the same flags as strings
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"caf\xC3\xA9\":1}", JL_OUTPUT_FLAGS_ASCII, "{\"caf\\u00e9\":1}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"it's\":1}", JL_OUTPUT_FLAGS_NONE, "{\"it's\":1}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"it's\":1}", JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES, "{'it\\'s':1}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"bare\":1,\"not bare\":2}", JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS, "{bare:1,\"not bare\":2}" ) );

    // A key that is not valid UTF-8 must be an error, the same as it is for a string
    JlDataObject* object = NULL;
    char* output = NULL;
    JL_ASSERT_SUCCESS( JlCreateObject( JL_DATA_TYPE_DICTIONARY, &object ) );
    JL_ASSERT_SUCCESS( JlAddNumberU64ToDictionaryObject( object, "\xF0\x9F\x98Truncated", 1 ) );
    JL_ASSERT_STATUS( JlOutputJson( object, false, &output ), JL_STATUS_INVALID_DATA );
    JL_ASSERT_NULL( output );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestEmptyKey
//
//  Regression: an empty string is a valid key name but was rejected.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestEmptyKey
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"\":1,\"a\":{\"\":[]}}", JL_OUTPUT_FLAGS_NONE, "{\"\":1,\"a\":{\"\":[]}}" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "{'':1}", JL_OUTPUT_FLAGS_NONE, "{\"\":1}" ) );

    // It can not be a bare keyword as there would be nothing there
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "{\"\":1,\"a\":2}", JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS, "{\"\":1,a:2}" ) );
    JlDataObject* object = NULL;
    JL_ASSERT_STATUS( JlParseJson( "{:1}", &object, NULL ), JL_STATUS_INVALID_DATA );
    JL_ASSERT_NULL( object );

    // It can be found and removed like any other key, and still can not be repeated or NULL
    JlDataObject* number = NULL;
    JL_ASSERT_SUCCESS( JlCreateObject( JL_DATA_TYPE_DICTIONARY, &object ) );
    JL_ASSERT_SUCCESS( JlAddNumberU64ToDictionaryObject( object, "", 5 ) );
    JL_ASSERT_STATUS( JlAddNumberU64ToDictionaryObject( object, "", 6 ), JL_STATUS_DICTIONARY_ITEM_REPEATED );
    JL_ASSERT_STATUS( JlAddNumberU64ToDictionaryObject( object, NULL, 7 ), JL_STATUS_INVALID_PARAMETER );
    JL_ASSERT_SUCCESS( JlGetObjectFromDictionaryByKey( object, "", &number ) );
    JL_ASSERT_SUCCESS( JlDetachObjectFromDictionaryObject( object, "" ) );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &number ) );
    JL_ASSERT_STATUS( JlGetObjectFromDictionaryByKey( object, "", &number ), JL_STATUS_NOT_FOUND );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestLocale
//
//  Regression: numbers were read and written using the decimal point of the current locale. So when that was a
//  comma 1.5 was read as 1, and was written as 1,5 which is not a number in json (and is two numbers in a list).
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestLocale
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    typedef struct
    {
        double      f64;
        float       f32;
    } FloatStruct;

    JlMarshallElement map[] = {
        JlMarshallFloat( FloatStruct, f64, "f64" ),
        JlMarshallFloat( FloatStruct, f32, "f32" ),
    };

    // Names of locales that have a comma for the decimal point. They are different on each platform and there might not
    // be one installed, in which case this still runs but with the default locale.
    char const* const localeNames[] = { "de_DE.UTF-8", "de_DE.utf8", "de_DE", "fr_FR.UTF-8", "fr_FR.utf8", "German_Germany.1252" };
    for( size_t i=0; i<NumElements(localeNames); i++ )
    {
        if( NULL != setlocale( LC_NUMERIC, localeNames[i] ) )
        {
            break;
        }
    }

    char const* const numbers = "[1.5,-0.25,1234567.875,1.5e-20,1e+100,3]";
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, numbers, JL_OUTPUT_FLAGS_NONE, numbers ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "[.5,5.,+1.5]", JL_OUTPUT_FLAGS_NONE, "[0.5,5,1.5]" ) );

    FloatStruct theStruct = {0};
    char* jsonString = NULL;
    JL_ASSERT_SUCCESS( JlJsonToStruct( "{\"f64\":1.5,\"f32\":-2.75}", map, NumElements(map), &theStruct, NULL ) );
    JL_ASSERT( 1.5 == theStruct.f64 );
    JL_ASSERT( -2.75f == theStruct.f32 );
    JL_ASSERT_SUCCESS( JlStructToJson( &theStruct, map, NumElements(map), false, &jsonString ) );
    JL_ASSERT( 0 == strcmp( jsonString, "{\"f64\":1.5,\"f32\":-2.75}" ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &jsonString ) );

    // A comma is never a decimal point in json, whatever the locale is
    JlDataObject* object = NULL;
    JL_ASSERT_SUCCESS( JlParseJson( "[1,5]", &object, NULL ) );
    JL_ASSERT( 2 == JlGetListCount( object ) );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );
    JL_ASSERT_SUCCESS( JlCreateObject( JL_DATA_TYPE_NUMBER, &object ) );
    JL_ASSERT_STATUS( JlSetObjectNumberString( object, ",5" ), JL_STATUS_INVALID_DATA );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );

    // Put back the default
    JL_ASSERT_NOT_NULL( setlocale( LC_NUMERIC, "C" ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestInfinityAndNan
//
//  Regression: Infinity and NaN were output as inf and nan, which is not valid in json or json5. Json has no way to
//  represent them so it must be an error, unless json5 is being output.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestInfinityAndNan
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    typedef struct
    {
        double      f64;
        float       f32;
    } FloatStruct;

    JlMarshallElement map[] = {
        JlMarshallFloat( FloatStruct, f64, "f64" ),
        JlMarshallFloat( FloatStruct, f32, "f32" ),
    };

    double const infinity = DBL_MAX * 2.0;
    double const nan = infinity - infinity;

    // Any of the J5 flags is enough for them to be allowed
    JL_OUTPUT_FLAGS const json5Flags[] = {
        JL_OUTPUT_FLAGS_JSON5,
        JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS,
        JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES,
        JL_OUTPUT_FLAGS_J5_ALLOW_HEX };
    for( size_t i=0; i<NumElements(json5Flags); i++ )
    {
        JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "[Infinity,-Infinity,NaN,1.5]", json5Flags[i], "[Infinity,-Infinity,NaN,1.5]" ) );
    }
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "[NaN]", JL_OUTPUT_FLAGS_J5_TRAILING_COMMAS, "[NaN,]" ) );

    // Structs, for both sizes of float
    FloatStruct const structs[] = {
        { infinity,     (float)-infinity },
        { -infinity,    (float)nan },
        { nan,          (float)infinity } };
    char const* const json5[] = { "{f64:Infinity,f32:-Infinity}", "{f64:-Infinity,f32:NaN}", "{f64:NaN,f32:Infinity}" };
    for( size_t i=0; i<NumElements(structs); i++ )
    {
        char* output = NULL;
        JL_ASSERT_STATUS( JlStructToJson( &structs[i], map, NumElements(map), false, &output ), JL_STATUS_INVALID_DATA );
        JL_ASSERT_NULL( output );
        JL_ASSERT_STATUS( JlStructToJsonEx( &structs[i], map, NumElements(map), JL_OUTPUT_FLAGS_ASCII | JL_OUTPUT_FLAGS_INDENT, &output ), JL_STATUS_INVALID_DATA );
        JL_ASSERT_NULL( output );
        JL_ASSERT_SUCCESS( JlStructToJsonEx( &structs[i], map, NumElements(map), JL_OUTPUT_FLAGS_JSON5, &output ) );
        if( NULL != output )
        {
            FloatStruct readBack = {0};
            JL_ASSERT( 0 == strcmp( output, json5[i] ) );
            JL_ASSERT_SUCCESS( JlJsonToStruct( output, map, NumElements(map), &readBack, NULL ) );
            JL_ASSERT( readBack.f64 == structs[i].f64  ||  ( readBack.f64 != readBack.f64 && 2 == i ) );
            JL_ASSERT( readBack.f32 == structs[i].f32  ||  ( readBack.f32 != readBack.f32 && 1 == i ) );
            JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );
        }
    }

    // One that is only too large for a float must still be an error, rather than becoming infinity
    FloatStruct theStruct = {0};
    JL_ASSERT_STATUS( JlJsonToStruct( "{\"f32\":1e39}", map, NumElements(map), &theStruct, NULL ), JL_STATUS_VALUE_OUT_OF_RANGE );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestNegativeZero
//
//  Regression: -0 is a valid integer in json but could not be unmarshalled into one, as it was stored as a float.
//  It still needs to keep its sign when used as a float.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestNegativeZero
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    typedef struct
    {
        int8_t      s8;
        int64_t     s64;
        uint16_t    u16;
        float       f32;
        double      f64;
    } NumberStruct;

    JlMarshallElement map[] = {
        JlMarshallSigned( NumberStruct, s8, "s8" ),
        JlMarshallSigned( NumberStruct, s64, "s64" ),
        JlMarshallUnsigned( NumberStruct, u16, "u16" ),
        JlMarshallFloat( NumberStruct, f32, "f32" ),
        JlMarshallFloat( NumberStruct, f64, "f64" ),
    };

    NumberStruct theStruct = { 1, 1, 1, 1.0f, 1.0 };
    JL_ASSERT_SUCCESS( JlJsonToStruct( "{\"s8\":-0,\"s64\":-0,\"u16\":-0,\"f32\":-0,\"f64\":-0}", map, NumElements(map), &theStruct, NULL ) );
    JL_ASSERT( 0 == theStruct.s8 );
    JL_ASSERT( 0 == theStruct.s64 );
    JL_ASSERT( 0 == theStruct.u16 );
    JL_ASSERT( 0.0f == theStruct.f32 && signbit( theStruct.f32 ) );
    JL_ASSERT( 0.0 == theStruct.f64 && signbit( theStruct.f64 ) );

    // Floats keep the sign when output, and can still be read back
    char* output = NULL;
    JL_ASSERT_SUCCESS( JlStructToJson( &theStruct, map, NumElements(map), false, &output ) );
    JL_ASSERT( 0 == strcmp( output, "{\"s8\":0,\"s64\":0,\"u16\":0,\"f32\":-0,\"f64\":-0}" ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "[0,-0,0.0,-0.0]", JL_OUTPUT_FLAGS_NONE, "[0,-0,0,-0]" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "[+0,-0x0]", JL_OUTPUT_FLAGS_NONE, "[0,-0]" ) );

    // Setting the same object to something else must not leave it as negative
    JlDataObject* object = NULL;
    double f64 = 1.0;
    JL_ASSERT_SUCCESS( JlParseJson( "-0", &object, NULL ) );
    JL_ASSERT( JL_NUM_TYPE_SIGNED == JlGetObjectNumberType( object ) );
    JL_ASSERT_SUCCESS( JlSetObjectNumberS64( object, 0 ) );
    JL_ASSERT_SUCCESS( JlGetObjectNumberF64( object, &f64 ) );
    JL_ASSERT( 0.0 == f64 && !signbit( f64 ) );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestEmptyStrings
//
//  Regression: an empty string was stored as a NULL, which is how a json null is stored. So it was output as null.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestEmptyStrings
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    typedef struct
    {
        char*       Str;
        char        FixStr [8];
        char**      StrArray;
        size_t      StrArrayCount;
        void*       Blob;
        size_t      BlobSize;
    } StringStruct;

    JlMarshallElement map[] = {
        JlMarshallString( StringStruct, Str, "str" ),
        JlMarshallStringFixed( StringStruct, FixStr, "fix" ),
        JlMarshallStringArray( StringStruct, StrArray, StrArrayCount, "array" ),
        JlMarshallBinary( StringStruct, Blob, BlobSize, "blob" ),
    };

    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, "[\"\",null,{\"\":\"\"}]", JL_OUTPUT_FLAGS_NONE, "[\"\",null,{\"\":\"\"}]" ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, "['',null]", JL_OUTPUT_FLAGS_J5_SINGLE_QUOTES, "['',null]" ) );

    // Empty strings are not NULL in the struct
    StringStruct theStruct = {0};
    char* output = NULL;
    JL_ASSERT_SUCCESS( JlJsonToStruct( "{\"str\":\"\",\"fix\":\"\",\"array\":[\"\",null],\"blob\":\"\"}", map, NumElements(map), &theStruct, NULL ) );
    JL_ASSERT( NULL != theStruct.Str && 0 == strcmp( theStruct.Str, "" ) );
    JL_ASSERT( 0 == strcmp( theStruct.FixStr, "" ) );
    JL_ASSERT( 2 == theStruct.StrArrayCount );
    JL_ASSERT( NULL != theStruct.StrArray[0] && 0 == strcmp( theStruct.StrArray[0], "" ) );
    JL_ASSERT_NULL( theStruct.StrArray[1] );

    // There is nothing to allocate for an empty blob, so that is still NULL
    JL_ASSERT_NULL( theStruct.Blob );
    JL_ASSERT( 0 == theStruct.BlobSize );

    JL_ASSERT_SUCCESS( JlStructToJson( &theStruct, map, NumElements(map), false, &output ) );
    JL_ASSERT( 0 == strcmp( output, "{\"str\":\"\",\"fix\":\"\",\"array\":[\"\",null],\"blob\":null}" ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );

    // A null is NULL. A fixed string does not have a pointer so it can only be empty
    JL_ASSERT_SUCCESS( JlJsonToStruct( "{\"str\":null,\"fix\":null}", map, NumElements(map), &theStruct, NULL ) );
    JL_ASSERT_NULL( theStruct.Str );
    JL_ASSERT( 0 == strcmp( theStruct.FixStr, "" ) );
    JL_ASSERT_SUCCESS( JlUnmarshallFreeStructAllocs( map, NumElements(map), &theStruct ) );

    // The string in an object can be set from itself
    JlDataObject* object = NULL;
    char const* string = NULL;
    JL_ASSERT_SUCCESS( JlCreateStringObject( "abc", &object ) );
    JL_ASSERT_SUCCESS( JlGetObjectString( object, &string ) );
    JL_ASSERT_SUCCESS( JlSetObjectString( object, string + 1 ) );
    JL_ASSERT_SUCCESS( JlGetObjectString( object, &string ) );
    JL_ASSERT( 0 == strcmp( string, "bc" ) );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestMaximumDepth
//
//  Regression: json nested to the maximum depth could be parsed, but the result could not be output as that had a
//  limit which was two levels lower.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestMaximumDepth
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    // Goes one over the maximum. Whatever can be parsed must also be able to be output, with any formatting.
    for( int depth=MAX_JSON_DEPTH-2; depth<=MAX_JSON_DEPTH+1; depth++ )
    {
        // With a value in the middle, with an empty list, and with nested dictionaries
        for( int type=0; type<3; type++ )
        {
            char json [ (MAX_JSON_DEPTH+1) * 6 + 2 ] = "";
            char const* const opening = 2 == type ? "{\"a\":" : "[";
            for( int i=0; i<depth; i++ ) { strcat( json, opening ); }
            if( 1 != type ) { strcat( json, "1" ); }
            for( int i=0; i<depth; i++ ) { strcat( json, 2 == type ? "}" : "]" ); }

            JlDataObject* object = NULL;
            JL_STATUS jlStatus = JlParseJsonEx( json, false, &object, NULL );
            JL_ASSERT( depth > MAX_JSON_DEPTH || JL_STATUS_SUCCESS == jlStatus );
            if( JL_STATUS_SUCCESS == jlStatus )
            {
                char* output = NULL;
                JL_ASSERT_SUCCESS( JlOutputJson( object, false, &output ) );
                JL_ASSERT( NULL != output && 0 == strcmp( output, json ) );
                JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );

                JL_ASSERT_SUCCESS( JlOutputJson( object, true, &output ) );
                JlDataObject* readBack = NULL;
                JL_ASSERT_SUCCESS( JlParseJsonEx( output, false, &readBack, NULL ) );
                JL_ASSERT_SUCCESS( JlFreeObjectTree( &readBack ) );
                JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );

                JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );
            }
            else
            {
                JL_ASSERT( JL_STATUS_JSON_NESTING_TOO_DEEP == jlStatus );
                JL_ASSERT_NULL( object );
            }
        }
    }

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestLargeOutput
//
//  Tests output that is much larger than the initial size of the output buffer, so that it has to grow several
//  times. This is done with a lot of small items, and with a large one that needs it to grow by more than double at
//  once.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestLargeOutput
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    size_t const largeSize = 500000;
    char* json = WjTestLib_MallocAndZero( largeSize + 100 );
    JL_ASSERT_NOT_NULL( json );
    if( NULL != json )
    {
        // List of numbers which are all different
        size_t length = 0;
        json[length++] = '[';
        for( int i=100000; length<largeSize; i++ )
        {
            length += sprintf( json + length, "%d,", i );
        }
        strcpy( json + length - 1, "]" );
        JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, json, JL_OUTPUT_FLAGS_NONE, json ) );

        // Bare keys are output in one go
        memset( json, 'a', largeSize );
        json[0] = '{';
        strcpy( json + largeSize, ":1}" );
        JL_ASSERT_SUCCESS( VerifyParseAndOutput( true, json, JL_OUTPUT_FLAGS_J5_USE_BARE_KEYWORDS, json ) );

        WjTestLib_Free( json );
    }

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  TestLargeDictionary
//
//  Tests adding, finding, and removing items in a large dictionary. Items have to stay in the order they were
//  added, but are found using a tree which is sorted by key. The keys are added in an order that is neither sorted
//  or reversed.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
WJTL_STATUS
    TestLargeDictionary
    (
        void
    )
{
    WJTL_STATUS TestReturn = WJTL_STATUS_SUCCESS;

    // The item at index i has key number ( i * step ) % numKeys. This goes through all of them in a scattered order as
    // the two numbers do not have a common factor.
    uint32_t const numKeys = 5000;
    uint32_t const step = 7919;

    JlDataObject* dictionaryObject = NULL;
    JlDataObject* object = NULL;
    char keyName [32];
    uint64_t u64 = 0;

    JL_ASSERT_SUCCESS( JlCreateObject( JL_DATA_TYPE_DICTIONARY, &dictionaryObject ) );
    for( uint32_t i=0; i<numKeys; i++ )
    {
        sprintf( keyName, "key%u", ( i * step ) % numKeys );
        JL_ASSERT_SUCCESS( JlAddNumberU64ToDictionaryObject( dictionaryObject, keyName, i ) );
        JL_ASSERT_STATUS( JlAddNumberU64ToDictionaryObject( dictionaryObject, keyName, i ), JL_STATUS_DICTIONARY_ITEM_REPEATED );
    }

    // Output it and read it back
    char* output = NULL;
    JL_ASSERT_SUCCESS( JlOutputJson( dictionaryObject, false, &output ) );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &dictionaryObject ) );
    JL_ASSERT_SUCCESS( VerifyParseAndOutput( false, output, JL_OUTPUT_FLAGS_NONE, output ) );
    JL_ASSERT_SUCCESS( JlParseJson( output, &dictionaryObject, NULL ) );
    JL_ASSERT_SUCCESS( JlFreeJsonStringBuffer( &output ) );

    // Find each one, then remove every key that is not a multiple of 3.
    for( uint32_t key=0; key<numKeys; key++ )
    {
        sprintf( keyName, "key%u", key );
        JL_ASSERT_SUCCESS( JlGetObjectFromDictionaryByKey( dictionaryObject, keyName, &object ) );
        JL_ASSERT_SUCCESS( JlGetObjectNumberU64( object, &u64 ) );
        JL_ASSERT( key == ( u64 * step ) % numKeys );
        if( 0 != key % 3 )
        {
            JL_ASSERT_SUCCESS( JlDetachObjectFromDictionaryObject( dictionaryObject, keyName ) );
            JL_ASSERT_SUCCESS( JlFreeObjectTree( &object ) );
            JL_ASSERT_STATUS( JlDetachObjectFromDictionaryObject( dictionaryObject, keyName ), JL_STATUS_NOT_FOUND );
        }
    }

    // What is left must still be in the order it was added
    JlDictionaryItem* enumerator = NULL;
    char const* foundKeyName = NULL;
    for( uint32_t i=0; i<numKeys; i++ )
    {
        uint32_t key = ( i * step ) % numKeys;
        sprintf( keyName, "key%u", key );
        if( 0 == key % 3 )
        {
            JL_ASSERT_SUCCESS( JlGetObjectFromDictionaryByKey( dictionaryObject, keyName, &object ) );
            JL_ASSERT_SUCCESS( JlGetObjectDictionaryNextItem( dictionaryObject, &object, &foundKeyName, &enumerator ) );
            JL_ASSERT( NULL != foundKeyName && 0 == strcmp( keyName, foundKeyName ) );
        }
        else
        {
            JL_ASSERT_STATUS( JlGetObjectFromDictionaryByKey( dictionaryObject, keyName, &object ), JL_STATUS_NOT_FOUND );
        }
    }
    JL_ASSERT_STATUS( JlGetObjectDictionaryNextItem( dictionaryObject, &object, &foundKeyName, &enumerator ), JL_STATUS_END_OF_DATA );
    JL_ASSERT_SUCCESS( JlFreeObjectTree( &dictionaryObject ) );

    return TestReturn;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PUBLIC FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JsonLibTests_RoundTrip_Register
//
//  Registers the tests with WjTestLib
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
void
    JsonLibTests_RoundTrip_Register
    (
        void
    )
{
    WjTestLib_NewGroup( "RoundTrip" );
    WjTestLib_AddTest( TestParseJson1AndOutput, "Parse/Output (Json1)" );
    WjTestLib_AddTest( TestParseJson5AndOutput, "Parse/Output (Json5)" );
    WjTestLib_AddTest( TestMarshallUnmarshall, "Marshall/Unmarshall" );
    WjTestLib_AddTest( TestRawUtf8, "RawUtf8" );
    WjTestLib_AddTest( TestKeyEscaping, "KeyEscaping" );
    WjTestLib_AddTest( TestEmptyKey, "EmptyKey" );
    WjTestLib_AddTest( TestLocale, "Locale" );
    WjTestLib_AddTest( TestInfinityAndNan, "InfinityAndNan" );
    WjTestLib_AddTest( TestNegativeZero, "NegativeZero" );
    WjTestLib_AddTest( TestEmptyStrings, "EmptyStrings" );
    WjTestLib_AddTest( TestMaximumDepth, "MaximumDepth" );
    WjTestLib_AddTest( TestLargeOutput, "LargeOutput" );
    WjTestLib_AddTest( TestLargeDictionary, "LargeDictionary" );
}
