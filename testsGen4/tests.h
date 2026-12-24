/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file tests.h
 *
 * \brief Common testing definitions, structures, and functions.
 *
 * End users shouldn't need to consume anything from this file, but library
 * developers will want to consult it for insight on test authoring.
 */

#ifndef LIBRBR_TESTSGEN4_TESTS_H
#define LIBRBR_TESTSGEN4_TESTS_H

#ifdef __cplusplus
extern "C" {
#endif

/* Required for printf. */
#include <stdio.h>

#include <stdlib.h>
/* Required for strcmp, strlen. */
#include <string.h>

#include "RBRGen4.h"
/* Required for the pool types in the *_POOL_DECL macros. */
#include "RBRGen4Configuration.h"
#include "RBRGen4Memory.h"
/* Required for RBRGen4Sample. */
#include "RBRGen4Realtime.h"

/**
 * \brief Assert that a condition is true.
 *
 * If the assertion fails, an error message will be printed containing the file
 * name and line number on which the macro invocation occurs, and the
 * surrounding function will `return false;`.
 *
 * \param [in] _condition the condition to test
 */
#define TEST_ASSERT(_condition)                                        \
    do {                                                               \
        if (!(_condition)) {                                           \
            printf(" assertion failure at %s:%d", __FILE__, __LINE__); \
            return false;                                              \
        }                                                              \
    } while (0)

/**
 * \brief Assert that two variables are equal.
 *
 * If the assertion fails, an error message will be printed containing the file
 * name and line number on which the macro invocation occurs and the expected
 * and actual values, and the surrounding function will `return false;`.
 *
 * Because \a _expected, \a _actual, and \a _type will be evaluated multiple
 * times by the macro, do not pass expressions having side effects.
 *
 * \param [in] _expected the expected value
 * \param [in] _actual the actual value
 * \param [in] _type a printf format string suitable for the values
 */
#define TEST_ASSERT_EQ(_expected, _actual, _type)        \
    do {                                                 \
        if ((_expected) != (_actual)) {                  \
            printf(" assertion failure at %s:%d:"        \
                   " expected " _type "; actual " _type, \
                   __FILE__,                             \
                   __LINE__,                             \
                   _expected,                            \
                   _actual);                             \
            return false;                                \
        }                                                \
    } while (0)

/**
 * \brief Assert that two float variables are equal.
 *
 * If the assertion fails, an error message will be printed containing the file
 * name and line number on which the macro invocation occurs and the expected
 * and actual values, and the surrounding function will `return false;`.
 *
 * Because \a _expected, \a _actual, and \a _eps will be evaluated multiple
 * times by the macro, do not pass expressions having side effects.
 *
 * \param [in] _expected the expected value
 * \param [in] _actual the actual value
 * \param [in] _eps the precision range for comparison
 */
#define TEST_ASSERT_FLOAT_EQ(_expected, _actual, _eps)                                      \
    do {                                                                                    \
        if (((_expected) < ((_actual) - (_eps))) || ((_expected) > ((_actual) + (_eps)))) { \
            printf(" assertion failure at %s:%d:"                                           \
                   " expected %f ; actual %f",                                              \
                   __FILE__,                                                                \
                   __LINE__,                                                                \
                   (double) (_expected),                                                    \
                   (double) (_actual));                                                     \
            return false;                                                                   \
        }                                                                                   \
    } while (0)

/**
 * \brief Assert that two enum members are equal.
 *
 * If the assertion fails, an error message will be printed containing the file
 * name and line number on which the macro invocation occurs and the expected
 * and actual members, and the surrounding function will `return false;`.
 *
 * Because \a _expected and \a _actual will be evaluated multiple times by
 * the macro, do not pass expressions having side effects.
 *
 * \param [in] _expected the expected enum member
 * \param [in] _actual the actual enum member
 * \param [in] _enum the type name of the enum of which the values are members
 */
#define TEST_ASSERT_ENUM_EQ(_expected, _actual, _enum) \
    do {                                               \
        if ((_expected) != (_actual)) {                \
            printf(" assertion failure at %s:%d:"      \
                   " expected %s; actual %s",          \
                   __FILE__,                           \
                   __LINE__,                           \
                   _enum##_name(_expected),            \
                   _enum##_name(_actual));             \
            return false;                              \
        }                                              \
    } while (0)

/**
 * \brief Assert that two strings are equal.
 *
 * If the assertion fails, an error message will be printed containing the file
 * name and line number on which the macro invocation occurs and the expected
 * and actual strings, and the surrounding function will `return false;`.
 *
 * Because \a _expected and \a _actual will be evaluated multiple times by
 * the macro, do not pass expressions having side effects.
 *
 * \param [in] _expected the expected string
 * \param [in] _actual the actual string
 */
#define TEST_ASSERT_STR_EQ(_expected, _actual)                                  \
    do {                                                                        \
        if (strcmp((_expected), (_actual)) != 0) {                              \
            int32_t _expectedLen = strlen(_expected);                           \
            int32_t _actualLen = strlen(_actual);                               \
            int32_t _expectedEscapedLen = _expectedLen * 4 + 1;                 \
            int32_t _actualEscapedLen = _actualLen * 4 + 1;                     \
            char *_expectedEscaped = (char *) malloc(_expectedEscapedLen);      \
            char *_actualEscaped = (char *) malloc(_actualEscapedLen);          \
            rbr_strnesccntrl(_expectedEscaped, _expected, _expectedEscapedLen); \
            rbr_strnesccntrl(_actualEscaped, _actual, _actualEscapedLen);       \
                                                                                \
            printf(" assertion failure at %s:%d:\n"                             \
                   "\texpected \"%s\"\n"                                        \
                   "\t  actual \"%s\"",                                         \
                   __FILE__,                                                    \
                   __LINE__,                                                    \
                   _expectedEscaped,                                            \
                   _actualEscaped);                                             \
                                                                                \
            free(_expectedEscaped);                                             \
            free(_actualEscaped);                                               \
            return false;                                                       \
        }                                                                       \
    } while (0)

/** \brief The size of the write buffer used for tests. */
#define TESTIOBUFFERS_WRITE_BUFFER_SIZE 4096

/** \brief Channel capacity given to test samples, lists and pools. */
#define TESTS_CHANNEL_MAX 32

/** \brief The characters terminating an instrument command. */
#define COMMAND_TERMINATOR "\r"

/** \brief The characters terminating an instrument command response. */
#define RESPONSE_TERMINATOR "\r\n"

/** \brief The size of the array for expectedCommand and response used in tests*/
#define COMMAND_RESPONSE_SIZE 1024

/**
 * \brief Declare an empty RBRGen4LabelList named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_LABEL_LIST_DECL(name, size_)              \
    RBRGen4Label name##Buffer[size_];                     \
    RBRGen4LabelList name = (RBRGen4LabelList)            \
    {                                                     \
        .size = (size_), .len = 0, .labels = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4ChannelReferenceList named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_CHANNEL_REFERENCE_LIST_DECL(name, size_)             \
    RBRGen4ChannelReference name##Buffer[size_];                     \
    RBRGen4ChannelReferenceList name = (RBRGen4ChannelReferenceList) \
    {                                                                \
        .size = (size_), .len = 0, .references = name##Buffer        \
    }

/**
 * \brief Declare a sample named \a name with readings storage for \a size_ channels.
 */
#define RBRGEN4_SAMPLE_DECL(name, size_)                               \
    double name##Readings[size_];                                      \
    RBRGen4Sample name = (RBRGen4Sample)                               \
    {                                                                  \
        .size = (size_), .channelCount = 0, .readings = name##Readings \
    }

/**
 * \brief Declare an empty RBRGen4ChannelPool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_CHANNEL_POOL_DECL(name, size_)          \
    RBRGen4Channel name##Buffer[size_];                 \
    RBRGen4ChannelPool name = (RBRGen4ChannelPool)      \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4GroupPool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_GROUP_POOL_DECL(name, size_)            \
    RBRGen4Group name##Buffer[size_];                   \
    RBRGen4GroupPool name = (RBRGen4GroupPool)          \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4SchedulePool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_SCHEDULE_POOL_DECL(name, size_)         \
    RBRGen4Schedule name##Buffer[size_];                \
    RBRGen4SchedulePool name = (RBRGen4SchedulePool)    \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4SubschedulePool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_SUBSCHEDULE_POOL_DECL(name, size_)         \
    RBRGen4Subschedule name##Buffer[size_];                \
    RBRGen4SubschedulePool name = (RBRGen4SubschedulePool) \
    {                                                      \
        .size = (size_), .len = 0, .pool = name##Buffer    \
    }

/**
 * \brief Declare an empty RBRGen4MessagePool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_MESSAGE_POOL_DECL(name, size_)          \
    RBRGen4Message name##Buffer[size_];                 \
    RBRGen4MessagePool name = (RBRGen4MessagePool)      \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4NotifierPool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_NOTIFIER_POOL_DECL(name, size_)         \
    RBRGen4Notifier name##Buffer[size_];                \
    RBRGen4NotifierPool name = (RBRGen4NotifierPool)    \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4ConfigPool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_CONFIG_POOL_DECL(name, size_)           \
    RBRGen4Config name##Buffer[size_];                  \
    RBRGen4ConfigPool name = (RBRGen4ConfigPool)        \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Declare an empty RBRGen4DatasetPool named \a name over a
 * buffer of \a size_ entries declared alongside it as `name##Buffer`.
 */
#define RBRGEN4_DATASET_POOL_DECL(name, size_)          \
    RBRGen4Dataset name##Buffer[size_];                 \
    RBRGen4DatasetPool name = (RBRGen4DatasetPool)      \
    {                                                   \
        .size = (size_), .len = 0, .pool = name##Buffer \
    }

/**
 * \brief Escape control characters in a string.
 *
 * Control characters (as defined by iscntrl(3)) are replaced in the
 * destination with the sequence “<XX>”. For the carriage return (`\r`) and
 * line feed (`\n`) characters, “XX” is “CR” and “LF”, respectively. For all
 * other control characters, it is the upper-case hexadecimal representation of
 * the character.
 *
 * No more than \a num characters will be written into the \a destination,
 * inclusive of the null terminator.
 *
 * \param [out] destination the destination string buffer
 * \param [in] source the source string
 * \param [in] num the maximum number of characters to write into the destination
 * \return the destination string buffer
 */
char *rbr_strnesccntrl(char *destination, const char *source, size_t num);

/**
 * \brief Prepare expectedCommand and response with correct terminator for TestIOBuffers.
 *
 * This function is usually used in tests to set parameters.
 *
 * Terminators are defined in tests.h as COMMAND_TERMINATOR and RESPONSE_TERMINATOR.
 * expectedCommand and response are defined in each test, and size is COMMAND_RESPONSE_SIZE.
 * expectedCommand will terminate with COMMAND_TERMINATOR, and response will terminate with
 * RESPONSE_TERMINATOR.
 *
 * \param [in] text the string used in command and appear in response
 * \param [out] expectedCommand the command expected to be written to TestIOBuffers.writeBuffer
 * \param [out] response the response expected to be in TestIOBuffers.readBuffer
 */
void rbr_prepareCommandResponse(const char *text, char *expectedCommand, char *response);

/**
 * \brief The I/O buffers used for tests.
 */
typedef struct TestIOBuffers {
    /** \brief The instrument under test will read from this buffer. */
    const char *readBuffer;
    /** \brief The size of the test read buffer. */
    int32_t readBufferSize;
    /** \brief How far into the read buffer the instrument has read. */
    int32_t readBufferPos;
    /**
     * \brief How many reads past the end of the read buffer succeed with no
     * data, as on a quiet link, before one fails.
     *
     * TestIOBuffers_init() sets it to 0, so that a test which reads more than
     * it should fails at once. A test of a timeout sets it afterwards, to more
     * reads than the timeout takes: a wait which never ends still fails.
     */
    int32_t idleReads;
    /** \brief The instrument under test will write back into this buffer. */
    char writeBuffer[TESTIOBUFFERS_WRITE_BUFFER_SIZE];
    /** \brief How far into the write buffer the instrument has written. */
    int32_t writeBufferPos;
    /** \brief The last sample received from the test instrument. */
    RBRGen4Sample streamSample;
    /** \brief Readings storage for TestIOBuffers.streamSample. */
    double streamReadings[TESTS_CHANNEL_MAX];
    /**
     * \brief A snapshot of TestIOBuffers.streamSample taken by the sample
     * callback, for when the library reuses that sample afterwards.
     */
    RBRGen4Sample deliveredSample;
    /** \brief Readings storage for TestIOBuffers.deliveredSample. */
    double deliveredReadings[TESTS_CHANNEL_MAX];
} TestIOBuffers;

/**
 * \brief (Re)initialize a set of test buffers.
 *
 * If \a readBufferSize is given as 0, its length will be determined
 * automatically with `strlen()`.
 *
 * \param [in,out] buffers the buffers to initialize
 * \param [in] readBuffer the new contents of the read buffer
 * \param [in] readBufferSize the length of the read buffer
 */
void TestIOBuffers_init(TestIOBuffers *buffers, const char *readBuffer, int32_t readBufferSize);

/**
 * \brief The tests' read callback: hand over the test read buffer, as much of
 * it as each read asks for.
 *
 * A test may call it from a read callback of its own.
 */
RBRGen4Error TestIOBuffers_read(const RBRGen4 *conn, void *data, int32_t *size);

/**
 * \brief Get a string name for a boolean value.
 *
 * Enables the use of TEST_ASSERT_ENUM_EQ with boolean values.
 *
 * \param [in] value the boolean value
 * \return a string name for the value
 */
const char *bool_name(bool value);

/**
 * \brief A function which puts one string of the caller's in its command: a
 * create, a delete or a post of one element of a pool, or a test's wrapper of
 * a getter or setter which copies the string into the object's label, a list
 * entry or a reference.
 *
 * \param [in] conn the instrument connection
 * \param [in] label the string
 * \return the function's result
 */
typedef RBRGen4Error TestLabelFunction(RBRGen4 *conn, const char *label);

/**
 * \brief Copy a test's string into a label array, `NULL` as an empty string,
 * for a TestLabelFunction which wraps a getter or setter.
 *
 * \param [out] destination the array
 * \param [in] label the string, or `NULL`
 */
#define TEST_COPY_LABEL(destination, label) \
    snprintf((destination), sizeof(destination), "%s", (label) == NULL ? "" : (label))

/**
 * \brief Check that \a function refuses every label which does not name one
 * element.
 *
 * `NULL`, an empty label, a label holding any character but a letter, a
 * digit, `_` or `-` (a space, a carriage return, a line feed and a `/` among
 * them), and `all` in any case, which the API reserves and matches without
 * regard to case, must each be refused with #RBRGEN4_INVALID_PARAMETER_VALUE
 * before anything is sent. Prints the first label which is not, if any.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] function the function under test
 * \return whether every label was refused
 */
bool TestLabel_refusesAll(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function);

/**
 * \brief Check that \a function sends every label the API allows, such as
 * `all_ctd`, `alltemps`, labels holding `-` and `_`, and one of
 * #RBRGEN4_LABEL_NAME_MAX characters.
 *
 * Each is sent as `<command> <label>`, and answered with the same echo.
 * Prints the first label which is not, if any.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] function the function under test
 * \param [in] command the command before the label, such as `group create`
 * \return whether every label was sent
 */
bool TestLabel_acceptsValid(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function,
                            const char *command);

/**
 * \brief Check that \a function refuses a label or reference inside a value
 * of its command (a list entry or a reference) when it holds a character
 * which would split or end the command.
 *
 * A space, a carriage return, a line feed, any other control character, DEL
 * and any byte from 0x80 on must each be refused with
 * #RBRGEN4_INVALID_PARAMETER_VALUE before anything is sent. Prints the first
 * value which is not, if any.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] function the function under test, which puts its argument in a value
 * \return whether every value was refused
 */
bool TestValue_refusesNonTokens(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function);

/**
 * \brief Check that \a function sends every printable value: channel labels,
 * aggregate channels, references, and the other printable characters (`all`,
 * `/`, `|`, `=`), which the instrument refuses when they name no object.
 *
 * Each is sent as \a format with the value in place of its `%s`, and answered
 * with the same echo. Prints the first value which is not, if any.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \param [in] function the function under test, which puts its argument in a value
 * \param [in] format the command expected, without its terminator, with one `%s`
 * \return whether every value was sent
 */
bool TestValue_sendsTokens(RBRGen4 *conn, TestIOBuffers *buffers, TestLabelFunction *function,
                           const char *format);

/**
 * \brief Declare a test function.
 *
 * \param [in] fn the name of the test function
 */
#define _TEST(fn) bool test_##fn(RBRGen4 *conn, TestIOBuffers *buffers)

/**
 * \brief Declare a test function for Logger4-generation instruments.
 *
 * \param [in] fn the name of the test function
 */
#define TEST_LOGGER4(fn) _TEST(fn##_l4)

/**
 * \brief An instrument test to be run.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] buffers the test I/O buffers
 * \return whether the test passed
 */
typedef bool InstrumentTestFunction(RBRGen4 *conn, TestIOBuffers *buffers);

/**
 * \brief Declaration of an instrument test.
 *
 * Instances are generated in `tests.c` at build time.
 */
typedef struct InstrumentTest {
    /** \brief The name of the test. */
    const char *name;
    /** \brief The instrument generation to which this test applies. */
    RBRCommonGeneration generation;
    /** \brief The test to be run. */
    InstrumentTestFunction *function;
} InstrumentTest;

/**
 * \brief All the instrument tests to run.
 *
 * Generated in `tests.c` at build time.
 */
extern InstrumentTest instrumentTests[];

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_TESTSGEN4_TESTS_H */
