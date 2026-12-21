#include "app/Buffer.hpp"
#include "http/Parser.hpp"
#undef NDEBUG
#include <cassert>

void check_fragmented(std::string_view message)
{
    HttpParser parser;
    Buffer input;
    for (std::size_t i = 0; i < message.size(); ++i)
    {
        input.append(message.substr(i, 1));
        auto result = parser.parse(input.readable());
        assert(result.status == (i + 1 == message.size() ? ParseStatus::Complete
                                                        : ParseStatus::NeedMoreData));
        input.consume(result.bytesConsumed);
        assert(input.size() == input.readable().size());
    }
    assert(input.empty());
    auto request = parser.takeRequest();
    assert(request.headers.size() == 2);
    assert(request.requestLine.path == "/echo");
    assert(request.body == "hello");
}

int main()
{
    const std::string start = "POST /echo HTTP/1.1\r\nHost: example.org\r\n";
    const std::string chunked = start + "Transfer-Encoding: chunked\r\n\r\n";
    check_fragmented(start + "Content-Length: 5\r\n\r\nhello");
    check_fragmented(chunked + "2\r\nhe\r\n3\r\nllo\r\n0\r\nX-Test: ok\r\n\r\n");

    HttpParser parser;
    Buffer input;
    const auto first = start + "Content-Length: 0\r\n\r\n";
    const std::string next = "GET / HTTP/1.1\r\nHost: example.org\r\nConnection: Close\r\n\r\n";
    input.append(first + next);
    auto result = parser.parse(input.readable());
    assert(result.status == ParseStatus::Complete && result.bytesConsumed == first.size());
    input.consume(result.bytesConsumed);
    parser.reset();
    result = parser.parse(input.readable());
    assert(result.status == ParseStatus::Complete && result.bytesConsumed == next.size());
    assert(!parser.takeRequest().metaData.keepAlive);

    auto reject = [](std::string_view wire, ParseError error)
    {
        auto parsed = HttpParser{}.parse(wire);
        assert(parsed.status == ParseStatus::Error && parsed.error == error);
    };
    reject("GET / HTTP/1.1\r\n\r\n", ParseError::MissingHost);
    reject(start + "HOST: other\r\n\r\n", ParseError::InvalidHeader);
    reject(start + "Content-Length: 0\r\ncOntent-Length: 1\r\n\r\n", ParseError::AmbiguousFraming);
    reject(start + "Content-Length: 1\r\nTransfer-Encoding: chunked\r\n\r\n", ParseError::AmbiguousFraming);
    reject(start + "Content-Length: -1\r\n\r\n", ParseError::InvalidContentLength);
    reject(start + "Content-Length: 10485761\r\n\r\n", ParseError::BodyTooLarge);
    assert(HttpParser{}.parse(start + "Content-Length: 10485760\r\n\r\n").status == ParseStatus::NeedMoreData);
    reject(chunked + "1\r\na\r\na00000\r\n", ParseError::BodyTooLarge);
    reject(chunked + "1\r\naX", ParseError::InvalidTransferEncoding);
    reject(chunked + "0\r\nHost: other\r\n\r\n", ParseError::InvalidTransferEncoding);
    reject(start + std::string(65536, 'a'), ParseError::HeadersTooLarge);
}
