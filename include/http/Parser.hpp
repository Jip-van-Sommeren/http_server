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
    RequestLine,
    Headers,
    FixedBody,
    ChunkSize,
    ChunkData,
    ChunkDataEnd,
    Trailers,
    Complete,
    Error
};

struct ChunkedBody
{
    std::string body;
    std::size_t bytesConsumed;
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

    std::size_t contentLength_ = 0;
    std::size_t bodyBytesRead_ = 0;
    std::size_t headerBytesRead_ = 0;
    bool parse_request_line(std::string_view line);
    std::expected<Header, ParseError> parse_header(std::string_view header);
    std::expected<std::optional<ChunkedBody>, ParseError>
    parse_chunked_body(std::string_view input);
};