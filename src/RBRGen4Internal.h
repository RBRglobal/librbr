/*
 * Copyright (c) 2018 RBR Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * \file RBRGen4Internal.h
 *
 * \brief Internal functions used across the library.
 *
 * Not intended for consumption by end users. As such, interfaces and contracts
 * defined within this file may be unstable from version to version. If there's
 * something in here you think you need, please let us know and we'll discuss
 * how to expose it stably.
 */

#ifndef LIBRBR_RBRGEN4INTERNAL_H
#define LIBRBR_RBRGEN4INTERNAL_H

#ifdef __cplusplus
extern "C" {
#endif

/* Required for offsetof. */
#include <stddef.h>

#include "RBRGen4.h"
#include "RBRGen4Realtime.h"

/** \brief Timestamp indicating that no instrument activity has occurred. */
#define RBRGEN4_NO_ACTIVITY ((RBRGen4DateTime) - 1)

/** \brief The terminator at the end of a command sent to the instrument. */
#define RBRGEN4_SEND_COMMAND_TERMINATOR     "\r"
/** \brief The length of the command terminator. */
#define RBRGEN4_SEND_COMMAND_TERMINATOR_LEN 1
/** \brief The terminator at the end of a command received from the instrument. */
#define RBRGEN4_RESPONSE_TERMINATOR         "\r\n"
/** \brief The length of the response terminator. */
#define RBRGEN4_RESPONSE_TERMINATOR_LEN     2
/** \brief The value an empty list is reported and sent as. */
#define RBRGEN4_EMPTY_LIST                  "none"
/** \brief The value an integer or real parameter which is not set is reported as. */
#define RBRGEN4_NOT_SET_NUMBER              "na"
/** \brief The value a label or reference parameter which is not set is reported as. */
#define RBRGEN4_NOT_SET_LABEL               "null"

/**
 * \brief Simple error-checked return around a function call.
 *
 * Evaluates the function call passed as \a op. If it returns a value other
 * than #RBRGEN4_SUCCESS, then that value is returned again. Useful for
 * forwarding errors from other API functions.
 */
#define RBR_TRY(op)                                \
    do {                                           \
        RBRGen4Error _tryErr;                      \
        if ((_tryErr = (op)) != RBRGEN4_SUCCESS) { \
            return _tryErr;                        \
        }                                          \
    } while (0)

/**
 * \brief Zero every member of a structure except one.
 *
 * \param [in,out] object a pointer to the structure
 * \param [in] member the name of the member to keep
 */
#define RBR_RESET_EXCEPT(object, member)                                       \
    do {                                                                       \
        char *_begin = (char *) (object);                                      \
        char *_keepBegin = (char *) &(object)->member;                         \
        char *_keepEnd = _keepBegin + sizeof((object)->member);                \
        memset(_begin, 0, (size_t) (_keepBegin - _begin));                     \
        memset(_keepEnd, 0, sizeof(*(object)) - (size_t) (_keepEnd - _begin)); \
    } while (0)

/**
 * \brief Send the contents of the command buffer to the instrument.
 *
 * Sends the first RBRGen4.commandBufferLength bytes of
 * RBRGen4Environment.command to the instrument. No formatting of the contents
 * of the buffer is performed; a buffer with no room left for a null byte is
 * refused, since it holds a command truncated by snprintf().
 *
 * You almost certainly want to use RBRGen4_sendCommand() instead unless
 * you have a specific requirement for custom buffer management (like sending
 * a very large command in multiple pieces).
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the command is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the buffer is full
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \see RBRGen4_sendCommand() to send a string command
 */
RBRGen4Error RBRGen4_sendBuffer(RBRGen4 *conn);

/**
 * \brief Format a command and send it to the instrument.
 *
 * The command will be formatted into RBRGen4Environment.command and
 * RBRGen4.commandBufferLength will be updated accordingly. If the command does
 * not include a terminating `\r\n`, it will be added for you.
 *
 * This function should only be used to send commands which don't produce any
 * response, or in conjunction with response parsing via
 * RBRGen4_readResponse(). If the command is known to produce a response
 * – even if you don't care about it – you should read it to get it out of the
 * response buffer. To combine command sending and response reading with basic
 * sanity-checking, use RBRGen4_converse().
 *
 * \param [in] conn the instrument connection
 * \param [in] command the command to send as a printf-style format string
 * \return #RBRGEN4_SUCCESS when the command is successfully written
 * \return #RBRGEN4_COMMAND_TOO_LONG when the formatted command is too large for the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \see RBRGen4_sendBuffer() to send raw data from the command buffer
 * \see RBRGen4_readResponse() to read the command response
 * \see RBRGen4_converse() for a send/receive shortcut
 */
RBRGen4Error RBRGen4_sendCommand(RBRGen4 *conn, const char *command, ...);

/**
 * \brief Start a new command in RBRGen4Environment.command.
 *
 * Discards whatever the buffer holds from the previous command, including a
 * length poisoned by a failed append, so that RBRGen4_appendCommand() writes
 * from the start of the buffer.
 *
 * \param [in] conn the instrument connection
 * \see RBRGen4_appendCommand() to add to the command
 */
void RBRGen4_beginCommand(RBRGen4 *conn);

/**
 * \brief Append formatted text to the command in RBRGen4Environment.command.
 *
 * Builds a command piece by piece, directly in the caller-supplied buffer,
 * for commands whose length is not known up front (label lists, coefficient
 * lists). Call RBRGen4_beginCommand() before the first piece, then send the
 * whole with RBRGen4_converseBuffer() or RBRGen4_sendBuffer().
 *
 * \param [in] conn the instrument connection
 * \param [in] command the text to append as a printf-style format string
 * \return #RBRGEN4_SUCCESS when the text is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when the text does not fit; the buffer then holds a truncated
 *         command which RBRGen4_sendBuffer() refuses
 * \see RBRGen4_appendLabelList() to append a label list
 * \see RBRGen4_converseBuffer() to send the buffer and await the response
 */
RBRGen4Error RBRGen4_appendCommand(RBRGen4 *conn, const char *command, ...);

/**
 * \brief Append a list, as a pipe-separated parameter value, to the command in
 * RBRGen4Environment.command.
 *
 * The implementation shared by the label list and the channel reference list:
 * the list is an array of \a size entries of \a entrySize bytes, the first
 * \a len of which are used. An empty list is written as `none`.
 *
 * \param [in] conn the instrument connection
 * \param [in] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] len the number of entries used
 * \param [in] size the number of entries \a entries holds
 * \return #RBRGEN4_SUCCESS when the list is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit; on any failure the buffer holds a
 *         truncated command which RBRGen4_sendBuffer() refuses
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a len does not fit the array, \a entries is `NULL`
 *         while \a len is not zero, or an entry is not a token (RBRGen4_isToken())
 * \see RBRGen4_appendLabelList() for a label list
 * \see RBRGen4_appendChannelReferenceList() for a channel reference list
 */
RBRGen4Error RBRGen4_appendList(RBRGen4 *conn, const char *entries, int32_t entrySize, int32_t len,
                                int32_t size);

/**
 * \brief Append a label list, as a pipe-separated parameter value, to the command in
 * RBRGen4Environment.command.
 *
 * An empty list is written as `none`.
 *
 * \param [in] conn the instrument connection
 * \param [in] labelList the labels to append
 * \return #RBRGEN4_SUCCESS when the list is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit; on any failure the buffer holds a
 *         truncated command which RBRGen4_sendBuffer() refuses
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a labelList is `NULL`, its length does not fit its
 *         array, it has labels but no array, or a label is not a token (RBRGen4_isToken())
 * \see RBRGen4_appendCommand()
 * \see RBRGen4_appendChannelReferenceList() for a channel reference list
 */
static inline RBRGen4Error RBRGen4_appendLabelList(RBRGen4 *conn, const RBRGen4LabelList *labelList)
{
    if (labelList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    return RBRGen4_appendList(conn,
                              (const char *) labelList->labels,
                              (int32_t) sizeof(*labelList->labels),
                              labelList->len,
                              labelList->size);
}

/**
 * \brief Append a channel reference list, as a pipe-separated parameter value, to the command in
 * RBRGen4Environment.command.
 *
 * Shares its implementation with RBRGen4_appendLabelList(), and behaves as it does.
 *
 * \param [in] conn the instrument connection
 * \param [in] referenceList the channel references to append
 * \return #RBRGEN4_SUCCESS when the list is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when the list does not fit; on any failure the buffer holds a
 *         truncated command which RBRGen4_sendBuffer() refuses
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a referenceList is `NULL`, its length does not fit
 *         its array, it has references but no array, or a reference is not a token
 *         (RBRGen4_isToken())
 * \see RBRGen4_appendCommand()
 */
static inline RBRGen4Error
RBRGen4_appendChannelReferenceList(RBRGen4 *conn, const RBRGen4ChannelReferenceList *referenceList)
{
    if (referenceList == NULL) {
        return RBRGEN4_INVALID_PARAMETER_VALUE;
    }
    return RBRGen4_appendList(conn,
                              (const char *) referenceList->references,
                              (int32_t) sizeof(*referenceList->references),
                              referenceList->len,
                              referenceList->size);
}

/**
 * \brief Read a response from the instrument.
 *
 * This function will block until a complete response is read, or until the
 * callback returns #RBRGEN4_TIMEOUT or #RBRGEN4_CALLBACK_ERROR.
 *
 * The response will be returned via RBRGen4Environment.response. The previous
 * complete response, if any, will be removed, and newly-read data will be
 * appended to any trailing incomplete response. Some minor parsing of the
 * response will be performed: any leading prompt will be stripped off; the
 * carriage return portion of the response line terminator will be replaced
 * with a null terminator; and RBRGen4.response and
 * RBRGen4.lastResponseLength will be populated appropriately.
 *
 * A line which starts with a period, once any prompt is stripped, is a busy
 * indicator, sent once a second while `settings busyindicator` is on and a
 * command is still running. It is skipped, whatever the setting, as no
 * response or sample starts with a period, and it restarts the wait:
 * \a startTime becomes the time it was read.
 *
 * If \a breakOnSample is true, then the function will return
 * #RBRGEN4_SAMPLE immediately after parsing a sample. Otherwise, it will
 * handle the sample then continue to read further responses.
 *
 * If \a sample is given as a non-`NULL` pointer and a sample response (either
 * streamed or fetched) is found, that sample will be written to \a sample.
 * Otherwise, sample data will be sent to the RBRGen4SampleCallback set
 * via RBRGen4Environment.sample, if populated. It doesn't make much sense
 * to set this without also passing \a breakOnSample as true; if
 * \a breakOnSample is false then \a sample will be populated with the most
 * recent sample incidentally encountered while parsing other responses.
 *
 * \param [in] conn the instrument connection
 * \param [in] breakOnSample whether to return early when a sample is parsed
 * \param [in,out] sample where to put a parsed sample; RBRGen4Sample.readings and
 *                        RBRGen4Sample.size must be set by the caller
 * \param [in,out] startTime when the caller began waiting for this response; a busy indicator
 *                           line sets it to the time the line was read
 * \param [in] timeout the longest to wait, in milliseconds, from \a startTime
 * \return #RBRGEN4_SUCCESS when a response was successfully read
 * \return #RBRGEN4_SAMPLE when a sample is read and \a breakOnSample is true
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when the response exceeds the buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_sendCommand() to send a command
 * \see RBRGen4_converse() for a send/receive shortcut
 */
RBRGen4Error RBRGen4_readResponse(RBRGen4 *conn, bool breakOnSample, RBRGen4Sample *sample,
                                  RBRGen4DateTime *startTime, RBRGen4DateTime timeout);

/**
 * \brief Send a command to the instrument and await an appropriate response.
 *
 * This function is more than just a combination of RBRGen4_sendCommand()
 * and RBRGen4_readResponse(): because it knows which command was sent,
 * it has some idea of which response should be received. As such, it will loop
 * on RBRGen4_readResponse() until the first word of the response matches
 * the command sent. That means that a #RBRGEN4_TIMEOUT error returned
 * from this function means that a timeout was reached waiting for the
 * _correct_ response, not just _any_ response.
 *
 * A line too long for the response buffer met while waiting is drained and
 * skipped, since it may be a streamed sample rather than the reply. If the
 * correct response then never arrives, the oversized line most likely was
 * it, and #RBRGEN4_RESPONSE_TOO_LONG is returned in place of the timeout.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the command to send as a printf-style format string
 * \return #RBRGEN4_SUCCESS when the command was successfully sent and a response was read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the formatted command is too large for the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a line too long for the response buffer was met and the
 *         correct response never arrived
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_sendCommand() to send a command
 * \see RBRGen4_readResponse() to read the command response
 */
RBRGen4Error RBRGen4_converse(RBRGen4 *conn, const char *command, ...);

/**
 * \brief Send the command already in RBRGen4Environment.command and await an appropriate response.
 *
 * The buffer form of RBRGen4_converse(), for commands assembled with
 * RBRGen4_appendCommand(). A terminator is added if the command lacks one.
 * The response matching and retry behaviour is exactly that of
 * RBRGen4_converse(); a retry resends the buffer as it stands.
 *
 * \param [in] conn the instrument connection
 * \return #RBRGEN4_SUCCESS when the command was successfully sent and a response was read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the buffer holds a truncated command or has no room for
 *         the terminator
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a line too long for the response buffer was met and the
 *         correct response never arrived
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_appendCommand() to build the command
 * \see RBRGen4_converseBufferWithin() to await the response for another time
 */
RBRGen4Error RBRGen4_converseBuffer(RBRGen4 *conn);

/**
 * \brief As RBRGen4_converseBuffer(), awaiting the response for \a timeout milliseconds instead of
 * RBRGen4.commandTimeout, which is left as it is.
 *
 * The response is recognised as RBRGen4_converseBuffer() recognises it, by its echo of the command
 * up to the first key.
 *
 * \param [in] conn the instrument connection
 * \param [in] timeout the longest to wait for the response, in milliseconds
 * \return as RBRGen4_converseBuffer()
 */
RBRGen4Error RBRGen4_converseBufferWithin(RBRGen4 *conn, RBRGen4DateTime timeout);

/**
 * \brief Await the reply to the command in RBRGen4Environment.command, sending it first or not.
 *
 * The implementation of RBRGen4_converseBufferWithin(). A caller which finds that the reply it was
 * given answers an earlier command, such as a download of other data, calls it without \a send to
 * go on waiting for its own. The command buffer must still hold the command, terminator included:
 * the reply is recognised by it, and it is sent again when the instrument met garbage before it.
 *
 * \param [in] conn the instrument connection
 * \param [in] send whether to send the command first
 * \param [in,out] startTime when the wait began, unless \a send; set when the command is sent, and
 *                           by each busy indicator line
 * \param [in] timeout the longest to wait for the response, in milliseconds, from \a startTime
 * \return as RBRGen4_converseBuffer()
 */
RBRGen4Error RBRGen4_awaitReply(RBRGen4 *conn, bool send, RBRGen4DateTime *startTime,
                                RBRGen4DateTime timeout);

/**
 * \brief Read a single boolean parameter from the instrument.
 *
 * This function is a convenience specialization over RBRGen4_converse()
 * and RBRGen4_readResponse(): it sends a command in the standard format
 * for retrieving a single parameter (`command parameter`), then parses the
 * response looking for the value of that single parameter.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the name of the command
 * \param [in] parameter the name of the parameter
 * \param [out] value the parameter value
 * \return #RBRGEN4_SUCCESS when the command was successfully sent and a response was read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_converse() to send a command
 * \see RBRGen4_readResponse() to read the command response
 * \see RBRGen4_getInt() for the integer equivalent
 */
RBRGen4Error RBRGen4_getBool(RBRGen4 *conn, const char *command, const char *parameter,
                             bool *value);

/**
 * \brief Read a single integer parameter from the instrument.
 *
 * This function is a convenience specialization over RBRGen4_converse()
 * and RBRGen4_readResponse(): it sends a command in the standard format
 * for retrieving a single parameter (`command parameter`), then parses the
 * response looking for the value of that single parameter.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the name of the command
 * \param [in] parameter the name of the parameter
 * \param [out] value the parameter value
 * \return #RBRGEN4_SUCCESS when the command was successfully sent and a response was read
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \see RBRGen4_converse() to send a command
 * \see RBRGen4_readResponse() to read the command response
 * \see RBRGen4_getBool() for the boolean equivalent
 */
RBRGen4Error RBRGen4_getInt(RBRGen4 *conn, const char *command, const char *parameter,
                            int32_t *value);

/**
 * \brief Read the labels of a collection (`group`, `schedule`, ...) into a
 * pool.
 *
 * The implementation shared by the pools: the pool is an array of \a size
 * elements of \a entrySize bytes, each of which starts with its label, a
 * `char[RBRGEN4_LABEL_NAME_MAX + 1]`; #RBR_ASSERT_LABEL_FIRST checks this of
 * each structure read through it. Every element is zeroed, then the labels of
 * the `list` the instrument reports are stored. A
 * label too long for its element keeps what fits, and the labels after it are
 * still read; labels past the pool's capacity are discarded. Either is
 * reported as #RBRGEN4_TRUNCATED.
 *
 * The collection's count and maximum count are read with RBRGen4_getInt().
 *
 * \param [in] conn the instrument connection
 * \param [in] command the collection's command, such as `group` or `channel system`
 * \param [out] pool the pool's array
 * \param [in] entrySize the size of one element of \a pool
 * \param [in] size the number of elements \a pool holds
 * \param [out] len the number of elements stored
 * \return #RBRGEN4_SUCCESS when every label is stored whole
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error
 * \return #RBRGEN4_TRUNCATED when a label was cut short, or labels past the pool's capacity were
 *         discarded
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a pool is `NULL` or \a size is not positive; the
 *         command is not sent
 */
RBRGen4Error RBRGen4_getPool(RBRGen4 *conn, const char *command, char *pool, int32_t entrySize,
                             int32_t size, int32_t *len);

/**
 * \brief Read the labels of a collection into a pool, and leave the rest of
 * each entry as its getter leaves what the instrument does not report.
 *
 * Only the labels are read: zeroed, the rest of an entry would read as the
 * first value of each of its enums. Otherwise as RBRGen4_getPool().
 *
 * \param [in] conn the instrument connection
 * \param [in] command the collection's command, such as `schedule`
 * \param [out] pool the pool's array
 * \param [in] entrySize the size of one element of \a pool
 * \param [in] size the number of elements \a pool holds
 * \param [out] len the number of elements stored
 * \param [in] reset sets every member of an entry but its label
 * \return as RBRGen4_getPool()
 */
RBRGen4Error RBRGen4_getResetPool(RBRGen4 *conn, const char *command, char *pool, int32_t entrySize,
                                  int32_t size, int32_t *len, void (*reset)(void *entry));

/**
 * \brief Fail the build unless a pool element type starts with its label, as
 * RBRGen4_getPool() needs.
 *
 * Expands to a file-scope typedef of an array whose size is -1, which does
 * not compile, unless \a type starts with a `label` member of
 * `sizeof(RBRGen4Label)` bytes. It costs no code or data. Use it once per
 * type, next to the type's pool function.
 *
 * \param [in] type the pool element type
 */
#define RBR_ASSERT_LABEL_FIRST(type)                                                           \
    typedef char type##_labelFirst[offsetof(type, label) == 0 &&                               \
                                           sizeof(((type *) 0)->label) == sizeof(RBRGen4Label) \
                                       ? 1                                                     \
                                       : -1]

/**
 * \brief Act on one element of a collection: send
 * `<command> <action> <label>`.
 *
 * The implementation shared by the pools' create and delete functions,
 * `group create g_1` and `group delete g_1`, and by any other action of the
 * same form, such as `message post m_1`. \a label must name exactly one
 * element (RBRGen4_isLabel()): in particular, it must not be `all` in any case,
 * which the API takes in a delete for every element of the pool.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the collection's command word, such as `group`
 * \param [in] action `create`, `delete`, or another action on one element, such as `post`
 * \param [in] label the element's label
 * \return #RBRGEN4_SUCCESS when the instrument accepts the command
 * \return #RBRGEN4_COMMAND_TOO_LONG when the command does not fit the command buffer
 * \return #RBRGEN4_TIMEOUT when a timeout occurs
 * \return #RBRGEN4_RESPONSE_TOO_LONG when a response does not fit the response buffer
 * \return #RBRGEN4_CALLBACK_ERROR returned by a callback
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument refuses the command, or another hardware
 *         error occurs
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when \a label does not name one element; the command
 *         is not sent
 * \see RBRGen4_poolDeleteAll() to delete every element
 * \see RBRGen4_getPool()
 */
RBRGen4Error RBRGen4_poolAction(RBRGen4 *conn, const char *command, const char *action,
                                const char *label);

/**
 * \brief Delete every element of a collection: send `<command> delete all`.
 *
 * The implementation shared by the pools' delete all functions. It is a
 * function of its own, not a label RBRGen4_poolAction() lets through, so that
 * no label a caller passes can delete every element.
 *
 * \param [in] conn the instrument connection
 * \param [in] command the collection's command word, such as `group`
 * \return as RBRGen4_poolAction()
 */
RBRGen4Error RBRGen4_poolDeleteAll(RBRGen4 *conn, const char *command);

/** \brief A parameter (key/value pair) from an instrument response. */
typedef struct RBRGen4ResponseParameter {
    /** \brief The number of index parameters prior to this parameter. */
    int32_t index;
    /** \brief The string value of the last index parameter. */
    char *indexValue;
    /** \brief The parameter key. */
    char *key;
    /** \brief The parameter value. */
    char *value;
    /** \brief The start of the next key. */
    char *nextKey;
} RBRGen4ResponseParameter;

/**
 * \brief Attempt to parse (tokenize/split key/value pairs) a command response.
 *
 * If \a command _points to_ `NULL` (not if it is `NULL` itself!), the function
 * will begin parsing from the beginning of the buffer. Otherwise, it will use
 * the contents of \a parameter to figure out where it stopped last time and
 * resume from there.
 *
 * If the command response is an array (e.g., `channel allindices`,
 * `calibration alllabels`), then \a parameter.index is incremented whenever
 * the delimiter is found.
 *
 * This function mutates the instrument response buffer. As such, it can't be
 * called more than once on the same response.
 *
 * \param [in] conn the instrument connection
 * \param [in,out] command the name of the command as indicated by the response
 * \param [in,out] parameter the most-recently-parsed response parameter
 */
void RBRGen4_parseResponse(RBRGen4 *conn, char **command, RBRGen4ResponseParameter *parameter);

/**
 * \brief Check for errors or warnings in an instrument response.
 *
 * Updates RBRGen4.response as appropriate.
 *
 * \param [in] conn the instrument connection
 * \param [in] beginning the beginning of the textual response
 * \param [in] end the end of the textual response
 * \return #RBRGEN4_SUCCESS when the response is neither a warning nor an error
 * \return #RBRGEN4_HARDWARE_ERROR when the instrument reports a hardware error or a warning
 */
RBRGen4Error RBRGen4_errorCheckResponse(RBRGen4 *conn, char *beginning, char *end);

/**
 * \brief Parse a sample's timestamp: either a date/time string (i.e.,
 * “YYYY-mm-dd HH:MM:SS.sss” format) or a bare count of milliseconds.
 *
 * If \a end is not given as `NULL`, it will be modified to point to the first
 * character after the timestamp in \a s. If the timestamp cannot be parsed, it
 * will be modified to point to `NULL`.
 *
 * \param [in] s the sample date/time string
 * \param [out] timestamp the parsed timestamp
 * \param [out] end the first character not parsed
 * \return #RBRGEN4_SUCCESS when the timestamp is successfully parsed
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the time is invalid
 */
RBRGen4Error RBRGen4DateTime_parseSampleTime(const char *s, RBRGen4DateTime *timestamp, char **end);

/**
 * \brief Parse a date/time string from a schedule setting (i.e.,
 * “YYYYmmddHHMMSS” format) to a timestamp.
 *
 * If \a end is not given as `NULL`, it will be modified to point to the first
 * character after the timestamp in \a s. If the timestamp cannot be parsed, it
 * will be modified to point to `NULL`.
 *
 * \param [in] s the schedule setting date/time string
 * \param [out] timestamp the parsed timestamp
 * \param [out] end the first character not parsed
 * \return #RBRGEN4_SUCCESS when the timestamp is successfully parsed
 * \return #RBRGEN4_INVALID_PARAMETER_VALUE when the time is invalid
 */
RBRGen4Error RBRGen4DateTime_parseScheduleTime(const char *s, RBRGen4DateTime *timestamp,
                                               char **end);

/**
 * \brief Append a timestamp as “YYYYmmddHHMMSS”, the form the `clock`, `deployment` and
 * `calibration` commands take, to the command in RBRGen4Environment.command.
 *
 * \param [in] conn the instrument connection
 * \param [in] timestamp the timestamp
 * \return #RBRGEN4_SUCCESS when the timestamp is appended
 * \return #RBRGEN4_COMMAND_TOO_LONG when it does not fit
 * \see RBRGen4_appendCommand()
 */
RBRGen4Error RBRGen4_appendDateTime(RBRGen4 *conn, RBRGen4DateTime timestamp);

/**
 * \brief Terminate the first value of a list, and find the next one.
 *
 * Instrument responses separate the values of a list-valued parameter with
 * vertical bars: `list=temperature_00|pressure_00`.
 * Iterate over one by walking the value returned until it is `NULL`.
 *
 * \param [in,out] value the list, terminated after its first value
 * \return the next value in the list, or NULL at the end of the list
 */
char *RBRGen4_splitListValue(char *value);

/**
 * \brief Copy a pipe-separated parameter value into a list.
 *
 * The implementation shared by the label list and the channel reference list:
 * the list is an array of \a size entries of \a entrySize bytes. `none`
 * yields a zero length. Values past the list's capacity are discarded, and a
 * value too long for an entry keeps what fits.
 *
 * \param [out] entries the list's array
 * \param [in] entrySize the size of one entry of \a entries
 * \param [in] size the number of entries \a entries holds
 * \param [out] len the number of entries stored
 * \param [in,out] value the response value, consumed in place
 * \return #RBRGEN4_SUCCESS when every value is stored whole
 * \return #RBRGEN4_TRUNCATED when values were discarded or cut short
 * \see RBRGen4_copyLabelList() for a label list
 * \see RBRGen4_copyChannelReferenceList() for a channel reference list
 */
RBRGen4Error RBRGen4_copyList(char *entries, int32_t entrySize, int32_t size, int32_t *len,
                              char *value);

/**
 * \brief Copy a pipe-separated parameter value into a label list.
 *
 * `none` yields a zero length. Labels past the list's capacity are
 * discarded, and a label too long for its entry keeps what fits.
 *
 * \param [in,out] labelList the caller-provided label list
 * \param [in,out] value the response value, consumed in place
 * \return #RBRGEN4_SUCCESS when every label is stored whole
 * \return #RBRGEN4_TRUNCATED when labels were discarded or cut short
 * \see RBRGen4_copyChannelReferenceList() for a channel reference list
 */
static inline RBRGen4Error RBRGen4_copyLabelList(RBRGen4LabelList *labelList, char *value)
{
    return RBRGen4_copyList((char *) labelList->labels,
                            (int32_t) sizeof(*labelList->labels),
                            labelList->size,
                            &labelList->len,
                            value);
}

/**
 * \brief Copy a pipe-separated parameter value into a channel reference list.
 *
 * Shares its implementation with RBRGen4_copyLabelList(), and behaves as it does.
 *
 * \param [in,out] referenceList the caller-provided channel reference list
 * \param [in,out] value the response value, consumed in place
 * \return #RBRGEN4_SUCCESS when every reference is stored whole
 * \return #RBRGEN4_TRUNCATED when references were discarded or cut short
 */
static inline RBRGen4Error
RBRGen4_copyChannelReferenceList(RBRGen4ChannelReferenceList *referenceList, char *value)
{
    return RBRGen4_copyList((char *) referenceList->references,
                            (int32_t) sizeof(*referenceList->references),
                            referenceList->size,
                            &referenceList->len,
                            value);
}

/**
 * \brief Whether \a label can name one object in a command: one or more
 * letters, digits, `_` or `-`, and not `all` in any case.
 *
 * The check every function makes before it puts a caller's label in a command
 * as the object it acts on, or as a segment of a dataset path: anything else
 * would not name one object. A space would send several arguments, a `/`
 * another path, and a carriage return or a line feed would end the command
 * there. The API reserves `all`, matches it without regard to case, and takes
 * it in a delete for every element of a pool; no route that reads or writes
 * one object takes it, and no object can be named so.
 *
 * \param [in] label the label, or `NULL`
 * \return whether \a label is a label
 */
bool RBRGen4_isLabel(const char *label);

/**
 * \brief Whether \a value is one token of a command: one or more printable
 * ASCII characters other than a space (`!` to `~`).
 *
 * The check made on a label or reference the caller puts inside a value: a
 * list entry, such as a channel, an aggregate channel such as
 * `mean_f32(temperature_00)` or a group, a single-valued reference such as
 * `s_1.mean_f32(pressure_00)`, or a calibration's `m` label. It is also made
 * on a channel's units, such as `mS/cm`. A space or a
 * control character, a carriage return or a line feed among them, would split
 * or end the command, and DEL and bytes from 0x80 on name nothing. Every other
 * character is sent: the instrument refuses a value which names no object.
 *
 * \param [in] value the value; not `NULL`
 * \return whether \a value is a token
 */
bool RBRGen4_isToken(const char *value);

/**
 * \brief Parse an integer parameter value which may be not set.
 *
 * The API gives counts and durations no maximum, and asks a host to parse
 * integers as signed 64-bit quantities, so the value is read with strtoll()
 * whatever the width of `long`.
 *
 * \param [in] value the response value
 * \return #RBRGEN4_NOT_SET for `na`, otherwise the decimal integer \a value holds
 * \see RBRGen4_parseReal() for a real parameter
 */
int64_t RBRGen4_parseInteger(const char *value);

/**
 * \brief Parse a real parameter value which may be not set.
 *
 * Every real parameter the library reads into a `float` goes through this
 * function, which reads a period as the decimal point whatever `LC_NUMERIC`
 * says (RBRGen4_parseDouble()).
 *
 * \param [in] value the response value
 * \return NaN for `na`, otherwise the number \a value holds
 * \see RBRGen4_parseInteger() for an integer parameter
 */
float RBRGen4_parseReal(const char *value);

/**
 * \brief strtod(), reading a period as the decimal point whatever
 * `LC_NUMERIC` says.
 *
 * Every number the instrument reports uses a period. A host application may
 * have set `LC_NUMERIC` to a locale whose decimal point is something else, in
 * which case strtod() stops at the period. The number is then parsed again in
 * the locale's form. Every real the library reads goes through this function,
 * directly or through RBRGen4_parseReal().
 *
 * \param [in] value the number
 * \param [out] end where the parse stopped in \a value, or NULL
 * \return the number
 */
double RBRGen4_parseDouble(const char *value, char **end);

/**
 * \brief Parse a number whose decimal point is a period while `LC_NUMERIC`'s
 * is not.
 *
 * The locale's decimal point is localeconv()'s, and a copy of the number with
 * it in place of each period is parsed instead. Called only by
 * RBRGen4_parseDouble(); it has a function of its own so that its buffers take
 * stack only in that case, never in the "C" locale.
 *
 * \param [in] value the number
 * \param [out] end where the parse stopped in \a value
 * \return the number
 */
double RBRGen4_parseDoubleInLocale(const char *value, char **end);

/**
 * \brief Append ` <key>=<value>` to the command, for an integer.
 *
 * Every 64-bit integer the library writes goes through this function, as the
 * printf() of some embedded C libraries, newlib-nano's among them, supports
 * none.
 *
 * \param [in] conn the instrument connection
 * \param [in] key the parameter's key
 * \param [in] value the parameter's value
 * \return as RBRGen4_appendCommand()
 * \see RBRGen4_appendReal() for a real
 */
RBRGen4Error RBRGen4_appendInteger(RBRGen4 *conn, const char *key, int64_t value);

/**
 * \brief Append ` <key>=<value>` to the command, for a real.
 *
 * Writes nine significant digits in the form of printf()'s `%.9g` in the "C"
 * locale, whatever `LC_NUMERIC` says; every float reads back unchanged.
 * printf() itself is not used because some embedded C libraries, newlib-nano
 * among them, leave its floating-point support out.
 *
 * \param [in] conn the instrument connection
 * \param [in] key the parameter's key
 * \param [in] value the parameter's value; NaN and the infinities are written `nan` and `inf`
 * \return as RBRGen4_appendCommand()
 * \see RBRGen4_appendInteger() for an integer
 */
RBRGen4Error RBRGen4_appendReal(RBRGen4 *conn, const char *key, float value);

/**
 * \brief Copy a label or reference parameter value which may be not set.
 *
 * One helper serves both: a label, such as a message label, and a reference
 * (RBRGen4ScheduleChannelReference), such as a notifier's. Pass the field and its `sizeof`,
 * as for snprintf().
 *
 * \param [out] destination the label or reference; an empty string for `null`
 * \param [in] size the size of \a destination
 * \param [in] value the response value
 * \return #RBRGEN4_SUCCESS when the value is copied whole
 * \return #RBRGEN4_TRUNCATED when the value does not fit; what fits is copied
 */
RBRGen4Error RBRGen4_copyNullable(char *destination, int32_t size, const char *value);

#ifdef __cplusplus
}
#endif

#endif /* LIBRBR_RBRGEN4INTERNAL_H */
