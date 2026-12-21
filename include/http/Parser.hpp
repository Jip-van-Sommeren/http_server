#pragma once

#include <span>
#include <expected>
#include "Request.hpp"

enum class TransferEncodingError
{
    InvalidEncoding,
    UnsupportedEncoding,
    DuplicateChunked,
    ChunkedNotLast,
    MissingChunked
};

enum class ParseStatus
{
    NeedMoreData,
    Complete,
    Error
};

enum class ParseError
{
    None,
    InvalidRequestLine,
    InvalidMethod,
    InvalidTarget,
    UnsupportedVersion,
    InvalidPath,
    InvalidHeader,
    MissingHost,
    InvalidContentLength,
    AmbiguousFraming,
    UnsupportedTransferEncoding,
    InvalidTransferEncoding,
    HeadersTooLarge,
    BodyTooLarge
};

struct ParseResult
{
    ParseStatus status;
    std::size_t bytesConsumed;
    ParseError error = ParseError::None;
};

enum class ParserState
{
    RequestLine = 0,
    Headers,
    FixedBody,
    ChunkSize,
    ChunkData,
    ChunkDataEnd,
    Trailers,
    Complete,
    Error
};

class HttpParser
{
public:
    HttpParser() = default;
    ~HttpParser() = default;
    ParseResult parse(std::span<const char> data);

    Request takeRequest();
    void reset();

private:
    ParserState state_ = ParserState::RequestLine;

    Request request_;

    std::size_t remaining_ = 0;
    std::size_t headerBytesRead_ = 0;
    ParseError error_ = ParseError::None;

    std::expected<RequestLine, ParseError> parse_request_line(std::string_view line);
    std::expected<Header, ParseError> parse_header(std::string_view header);
    ParseError finish_headers();
};
