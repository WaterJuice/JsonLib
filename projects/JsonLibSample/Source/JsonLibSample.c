////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  JsonLibSample
//
//  Sample program using JsonLib
//
//  This is free and unencumbered software released into the public domain - November 2019 waterjuice.org
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  IMPORTS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "JsonLib.h"
#include "../Source/JlMemory.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PRIVATE FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  ReadFileIntoMemory
//
//  Reads an entire text file into memory. Allocates the space for it. This will be read as a string and zero
//  terminated. An empty file is read as an empty string. The size of the file does not need to be known first, so
//  this also works for something like a pipe.
//  Returns true if success. If it fails then *pIsMissing is set to true if that is because there is no such file.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    ReadFileIntoMemory
    (
        char const*     Filename,                   // [in]
        char**          pStringData,                // [out]
        bool*           pIsMissing                  // [out]
    )
{
    bool success = false;

    *pStringData = NULL;

    errno = 0;
    FILE* file = fopen( Filename, "rt" );
    *pIsMissing = NULL == file && ENOENT == errno;
    if( NULL != file )
    {
        char* buffer = NULL;
        size_t bufferSize = 0;
        size_t amountRead = 0;

        success = true;
        while( success && !feof( file ) )
        {
            // Make sure there is room to read something and then zero terminate it
            if( bufferSize - amountRead < 2 )
            {
                size_t newSize = 0 == bufferSize ? 16*1024 : bufferSize * 2;
                char* newBuffer = newSize > bufferSize ? realloc( buffer, newSize ) : NULL;
                if( NULL != newBuffer )
                {
                    buffer = newBuffer;
                    bufferSize = newSize;
                }
                else
                {
                    // Out of memory
                    success = false;
                }
            }

            if( success )
            {
                amountRead += fread( buffer + amountRead, 1, bufferSize - amountRead - 1, file );
                success = !ferror( file );
            }
        }

        if( success && NULL != memchr( buffer, 0, amountRead ) )
        {
            // This is not a text file. If it was used as a string then everything after the zero would be ignored.
            success = false;
        }

        if( success )
        {
            buffer[amountRead] = 0;     // zero terminate
            *pStringData = buffer;
        }
        else
        {
            free( buffer );
        }

        fclose( file );
    }

    return success;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  SaveTextFile
//
//  Writes a zero terminated string out as a text file.
//  Returns true if success.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
static
bool
    SaveTextFile
    (
        char const*     Filename,                   // [in]
        char const*     StringData                  // [in]
    )
{
    bool success;

    FILE* file = fopen( Filename, "w+t" );
    if( NULL != file )
    {
        int amount;
        amount = (int)fprintf( file, "%s", StringData );

        if( amount >= 0 )
        {
            success = true;
        }
        else
        {
            // Failed to write file
            success = false;
        }

        if( 0 != fclose( file ) )
        {
            // The last of the data is only written when it is closed
            success = false;
        }
    }
    else
    {
        success = false;
    }

    return success;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  PUBLIC FUNCTIONS
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//  main
//
//  Entry point.
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
int
main
    (
        int     ArgC,
        char**  ArgV
    )
{
    int result = 0;

    // The structure that represents the JSON file
    typedef struct
    {
        char* Name;
        uint32_t NumRuns;
    } SampleConfigStruct;

    // Mapping of JSON elements to structure elements
    JlMarshallElement marshalSampleConfigStruct[] =
    {
        JlMarshallString( SampleConfigStruct, Name, "Name" ),
        JlMarshallUnsigned( SampleConfigStruct, NumRuns, "NumRuns" ),
    };
    size_t marshalSampleConfigStructCount = sizeof(marshalSampleConfigStruct)/sizeof(marshalSampleConfigStruct[0]);

    SampleConfigStruct myConfig = {0};

    if( 2 != ArgC )
    {
        printf(
            "Syntax:\n"
            "  JsonLibSample <SampleJsonFile>\n"
            "\n" );
        result = 1;
    }
    else
    {
        char const* inputFilename = ArgV[1];
        bool success;
        bool isMissing = false;
        char* inputJsonString = NULL;
        JL_STATUS jlStatus;
        size_t errorAtPos = 0;

        success = ReadFileIntoMemory( inputFilename, &inputJsonString, &isMissing );
        if( success )
        {

            // Unmarshall the JSON into the structure.
            jlStatus = JlJsonToStruct( inputJsonString, marshalSampleConfigStruct, marshalSampleConfigStructCount, &myConfig, &errorAtPos );

            // The structure has its own copy of everything, so the JSON is no longer needed.
            free( inputJsonString );
            inputJsonString = NULL;

            if( JL_STATUS_SUCCESS == jlStatus )
            {
                // Increment the run count
                myConfig.NumRuns += 1;
            }
            else
            {
                printf( "Failed to parse json in file: %s Position: %u\n", inputFilename, (uint32_t)errorAtPos );
                result = 3;
                success = false;
            }
        }
        else if( !isMissing )
        {
            // There is a file but it can't be read. Don't go any further as that would replace it.
            printf( "Failed to read file: %s\n", inputFilename );
            result = 2;
        }
        else
        {
            // No Json file, so create new struct
            myConfig.NumRuns = 1;
            success = true;
        }

        if( success && NULL == myConfig.Name )
        {
            // Either this is a new file, or there was no name in the JSON. Items that are not in the JSON are left as
            // they were in the structure, which is NULL here. This has to be allocated as it will be deallocated with
            // the rest of the structure.
            myConfig.Name = JlStrDup( "Example Json File" );
            success = NULL != myConfig.Name;
            if( !success )
            {
                printf( "Out of memory\n" );
                result = 6;
            }
        }

        if( success )
        {
            // Print info
            printf( "Name: %s\nNumRuns: %u\n", myConfig.Name, myConfig.NumRuns );

            // Now generate new Json
            char* outputJsonString = NULL;
            jlStatus = JlStructToJson( &myConfig, marshalSampleConfigStruct, marshalSampleConfigStructCount, true, &outputJsonString );
            if( JL_STATUS_SUCCESS == jlStatus )
            {
                // Save json file back out
                success = SaveTextFile( inputFilename, outputJsonString );
                if( success )
                {
                    // Success
                }
                else
                {
                    printf( "Failed to write Json back out to file: %s\n", inputFilename );
                    result = 5;
                }

                JlFreeJsonStringBuffer( &outputJsonString );
            }
            else
            {
                printf( "Failed to generate Json\n" );
                result = 4;
            }

            JlUnmarshallFreeStructAllocs( marshalSampleConfigStruct, marshalSampleConfigStructCount, &myConfig );
        }
    }

    return result;
}
