#include "http/Parser.hpp"
#include <ranges>
#include <iterator>
#include <algorithm>
#include <charconv>
#include <string_view>
#include <cstddef>
#include <cctype>
#include <expected>

std::string_view trim_ows(std::string_view value);
constexpr bool is_tchar(unsigned char c);
constexpr char ascii_tolower(char c) noexcept;

bool iequals(std::string_view a, std::string_view b)
{
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y)
                              { return std::tolower(x) == std::tolower(y); });
}

std::expected<std::vector<TransferEncoding>, ParseError>
parse_transfer_encoding(std::string_view value)
{
    using Encoding = TransferEncoding;

    std::vector<Encoding> encodings;
    bool seenChunked = false;

    if (value.empty())
        return std::unexpected(ParseError::InvalidTransferEncoding);

    for (auto section : value | std::views::split(','))
    {
        auto token = trim_ows(std::string_view(section));

        if (token.empty() || !std::ranges::all_of(token, is_tchar))
            return std::unexpected(ParseError::InvalidTransferEncoding);

        if (seenChunked)
        {
            if (iequals(token, "chunked"))
                return std::unexpected(ParseError::InvalidTransferEncoding);

            return std::unexpected(ParseError::InvalidTransferEncoding);
        }

        if (iequals(token, "chunked"))
        {
            encodings.push_back(Encoding::Chunked);
            seenChunked = true;
        }
        else if (iequals(token, "gzip"))
            encodings.push_back(Encoding::Gzip);
        else if (iequals(token, "deflate"))
            encodings.push_back(Encoding::Deflate);
        else if (iequals(token, "compress"))
            encodings.push_back(Encoding::Compress);
        else
            return std::unexpected(ParseError::UnsupportedTransferEncoding);
    }

    if (!seenChunked)
        return std::unexpected(ParseError::InvalidTransferEncoding);

    return encodings;
}

std::expected<std::string, ParseError>
parse_quoted_string(std::string_view &value)
{
    if (!value.starts_with('"'))
        return std::unexpected(ParseError::InvalidHeader);

    value.remove_prefix(1);

    std::string result;

    while (!value.empty())
    {
        unsigned char c = value.front();
        value.remove_prefix(1);

        if (c == '"')
            return result;

        if (c == '\\')
        {
            if (value.empty())
                return std::unexpected(ParseError::InvalidHeader);

            c = value.front();
            value.remove_prefix(1);
        }

        // Reject invalid control characters.
        if ((c < 0x20 && c != '\t') || c == 0x7F)
            return std::unexpected(ParseError::InvalidHeader);

        result.push_back(static_cast<char>(c));
    }

    // Missing closing quote.
    return std::unexpected(ParseError::InvalidHeader);
}

std::expected<MediaType, ParseError>
parse_media_type(std::string_view value)
{
    constexpr auto error =
        std::unexpected(ParseError::InvalidHeader);

    auto params_pos = value.find(';');
    auto raw_media_type = trim_ows(value.substr(0, params_pos));

    auto slash_pos = raw_media_type.find('/');

    if (slash_pos == std::string_view::npos)
        return error;

    auto type = raw_media_type.substr(0, slash_pos);
    auto sub_type = raw_media_type.substr(slash_pos + 1);

    if (type.empty() || sub_type.empty() ||
        !std::ranges::all_of(type, is_tchar) ||
        !std::ranges::all_of(sub_type, is_tchar))
    {
        return error;
    }

    MediaType media_type{
        type | std::views::transform(ascii_tolower) | std::ranges::to<std::string>(),

        sub_type | std::views::transform(ascii_tolower) | std::ranges::to<std::string>(),

        {}};

    // No parameters.
    if (params_pos == std::string_view::npos)
        return media_type;

    value.remove_prefix(params_pos);

    while (!value.empty())
    {
        if (!value.starts_with(';'))
            return error;

        value.remove_prefix(1);
        value = trim_ows(value);

        // HTTP allows empty parameter entries.
        if (value.empty() || value.starts_with(';'))
            continue;

        // Parse parameter name.
        auto name_end = value.find('=');

        if (name_end == std::string_view::npos)
            return error;

        auto name = value.substr(0, name_end);

        if (name.empty() ||
            !std::ranges::all_of(name, is_tchar))
        {
            return error;
        }

        value.remove_prefix(name_end + 1);

        // Parse parameter value.
        std::string param_value;

        if (value.starts_with('"'))
        {
            auto parsed = parse_quoted_string(value);

            if (!parsed)
                return std::unexpected(parsed.error());

            param_value = std::move(*parsed);
        }
        else
        {
            auto end = value.find(';');
            auto token = trim_ows(value.substr(0, end));

            if (token.empty() ||
                !std::ranges::all_of(token, is_tchar))
            {
                return error;
            }

            // No whitespace immediately after '='.
            if (token.data() != value.data())
                return error;

            param_value = std::string{token};

            value.remove_prefix(
                end == std::string_view::npos
                    ? value.size()
                    : end);
        }

        std::string lower_name{name};

        std::ranges::transform(
            lower_name,
            lower_name.begin(),
            ascii_tolower);

        // Reject duplicate parameter names.
        if (std::ranges::any_of(
                media_type.parameters,
                [&](const auto &param)
                {
                    return param.first == lower_name;
                }))
        {
            return error;
        }

        media_type.parameters.emplace_back(
            std::move(lower_name),
            std::move(param_value));

        value = trim_ows(value);
    }

    return media_type;
}

std::optional<std::size_t> parse_chunk_size(std::string_view value)
{
    if (value.empty())
        return std::nullopt;

    std::string_view sizeToken = "1A";
    std::size_t chunkSize{};

    auto [ptr, ec] = std::from_chars(
        sizeToken.data(),
        sizeToken.data() + sizeToken.size(),
        chunkSize,
        16);

    if (ec != std::errc{} || ptr != value.data() + value.size())
        return std::nullopt;

    return chunkSize;
}

std::optional<std::size_t> parse_content_length(std::string_view value)
{
    if (value.empty())
        return std::nullopt;

    std::size_t length{};

    auto [ptr, ec] = std::from_chars(
        value.data(),
        value.data() + value.size(),
        length);

    if (ec != std::errc{} || ptr != value.data() + value.size())
        return std::nullopt;

    return length;
}

std::string_view trim_ows(std::string_view value)
{
    while (!value.empty() &&
           (value.front() == ' ' || value.front() == '\t'))
        value.remove_prefix(1);

    while (!value.empty() &&
           (value.back() == ' ' || value.back() == '\t'))
        value.remove_suffix(1);

    return value;
}

constexpr bool is_tchar(unsigned char c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') ||
           std::string_view{"!#$%&'*+-.^_`|~"}.find(c) != std::string_view::npos;
}

constexpr char ascii_tolower(char c) noexcept
{
    return c >= 'A' && c <= 'Z'
               ? static_cast<char>(c + ('a' - 'A'))
               : c;
}

std::expected<Header, ParseError> HttpParser::parse_header(std::string_view header)
{
    auto pos = header.find(':');

    if (pos == std::string_view::npos)
    {
        // Invalid header
        return std::unexpected(ParseError::InvalidHeader);
    }

    auto name = header.substr(0, pos);
    if (name.empty() || !std::ranges::all_of(name, is_tchar))
    {
        // Invalid header name
        return std::unexpected(ParseError::InvalidHeader);
    }
    auto value = trim_ows(header.substr(pos + 1));
    if (std::ranges::contains(request_.headers, header, &Header::name))
    {
        return std::unexpected(ParseError::InvalidHeader);
    }
    std::string lower_name{name};

    std::ranges::transform(
        lower_name,
        lower_name.begin(),
        ascii_tolower);

    return Header{std::move(lower_name), std::string{value}};
}

std::optional<HttpVersion> parse_version(std::string_view version)
{
    if (version.size() != 8 ||
        !version.starts_with("HTTP/") ||
        version[6] != '.' ||
        version[5] < '0' || version[5] > '9' ||
        version[7] < '0' || version[7] > '9')
    {
        return std::nullopt;
    }

    return HttpVersion{
        version[5] - '0',
        version[7] - '0'};
}

std::pair<std::string_view, std::optional<std::string_view>>
parse_target(std::string_view target)
{
    auto pos = target.find('?');

    auto path = target.substr(0, pos);

    auto query = pos != std::string_view::npos
                     ? std::optional{target.substr(pos + 1)}
                     : std::nullopt;

    return {path, query};
}

bool HttpParser::parse_request_line(std::string_view line)
{

    auto sections = line | std::views::split(' ');
    if (auto count = std::ranges::distance(sections); count != 3)
        return false;

    auto it = sections.begin();
    auto end = sections.end();

    std::string_view methodToken, targetToken, versionToken;

    if (it != end)
    {
        methodToken = std::string_view(*it++);
        if (const auto method = get_method_from_string(methodToken); method != Method::Unknown)
        {
            request_.method = method;
            request_.methodToken = methodToken;
        }
        else
            return false;
    }

    if (it != end)
    {
        targetToken = std::string_view(*it++);
        if (targetToken.empty() || !targetToken.starts_with('/'))
        {
            // for now only support origin-form
            return false;
        }
        request_.target = targetToken;
        auto [path, query] = parse_target(targetToken);
        request_.path = path;
        request_.query = query;
    }

    if (it != end)
    {
        versionToken = std::string_view(*it++);
        if (const auto parsed_version = parse_version(versionToken); parsed_version)
            request_.version = *parsed_version;
        else
            return false;
    }

    return true;
}

Request HttpParser::takeRequest()
{
    return request_;
}
void HttpParser::reset()
{
    state_ = ParserState::RequestLine;
    request_ = Request{};

    contentLength_ = 0;
    bodyBytesRead_ = 0;
}

std::expected<std::optional<ChunkedBody>, ParseError>
HttpParser::parse_chunked_body(std::string_view input)
{
    std::string body;
    const auto originalSize = input.size();

    constexpr std::size_t maxBodySize = 10 * 1024 * 1024;

    constexpr auto error =
        std::unexpected(ParseError::InvalidHeader);

    while (true)
    {
        auto lineEnd = input.find("\r\n");

        if (lineEnd == std::string_view::npos)
            return std::nullopt;

        auto sizeToken = input.substr(0, lineEnd);

        // This initial implementation does not support
        // chunk extensions.
        if (sizeToken.empty())
            return error;

        std::size_t chunkSize{};

        auto [ptr, ec] = std::from_chars(
            sizeToken.data(),
            sizeToken.data() + sizeToken.size(),
            chunkSize,
            16);

        if (ec != std::errc{} ||
            ptr != sizeToken.data() + sizeToken.size())
        {
            return error;
        }

        input.remove_prefix(lineEnd + 2);

        // Last chunk.
        if (chunkSize == 0)
        {
            // Parse optional trailer headers.
            while (true)
            {
                auto trailerEnd = input.find("\r\n");

                if (trailerEnd == std::string_view::npos)
                    return std::nullopt;

                if (trailerEnd == 0)
                {
                    input.remove_prefix(2);

                    return ChunkedBody{
                        std::move(body),
                        originalSize - input.size()};
                }

                auto trailer = parse_header(
                    input.substr(0, trailerEnd));

                if (!trailer)
                    return std::unexpected(trailer.error());

                // Validate trailer fields before discarding them.
                if (trailer->name == "content-length" ||
                    trailer->name == "transfer-encoding" ||
                    trailer->name == "host")
                {
                    return error;
                }

                input.remove_prefix(trailerEnd + 2);
            }
        }

        // Prevent overflow and excessive memory usage.
        if (chunkSize > maxBodySize - body.size())
            return error;

        if (input.size() < chunkSize)
            return std::nullopt;

        if (input.size() - chunkSize < 2)
            return std::nullopt;

        if (input.substr(chunkSize, 2) != "\r\n")
            return error;

        body.append(input.substr(0, chunkSize));

        input.remove_prefix(chunkSize + 2);
    }
}

ParseResult HttpParser::parse(std::span<const char> data)
{
    if (data.empty())
        return ParseResult{ParseStatus::Error, std::size_t{0}};
    std::string_view input(data.data(), data.size());

    auto lineEnd = input.find("\r\n");
    auto pos = input.find("\r\n\r\n");

    if (lineEnd == std::string_view::npos ||
        pos == std::string_view::npos)
    {
        return {ParseStatus::NeedMoreData, 0, ParseError::None};
    }

    auto requestLine = input.substr(0, lineEnd);

    auto head = pos == lineEnd
                    ? std::string_view{}
                    : input.substr(lineEnd + 2, pos - lineEnd - 2);

    auto remaining = input.substr(pos + 4);

    std::size_t bytes_consumed = pos + 4;

    if (!parse_request_line(requestLine))
    {
        return {
            ParseStatus::Error,
            0,
            ParseError::InvalidRequestLine};
    }

    state_ = ParserState::Headers;

    for (auto section : head | std::views::split(std::string_view{"\r\n"}))
    {
        auto header = parse_header(std::string_view(section));

        if (!header)
            return {ParseStatus::Error, 0, header.error()};

        request_.headers.push_back(std::move(*header));
    }

    auto content_length_header_it = std::ranges::find(request_.headers, "content-length", &Header::name);

    auto transfer_encoding_header_it = std::ranges::find(request_.headers, "transfer-encoding", &Header::name);

    if (content_length_header_it != request_.headers.end() && transfer_encoding_header_it != request_.headers.end())
    {
        // not allowed
        return {ParseStatus::Error, 0, ParseError::InvalidHeader};
    }

    if (content_length_header_it != request_.headers.end())
    {
        auto contentLength =
            parse_content_length(content_length_header_it->value);

        if (!contentLength)
        {
            return {
                ParseStatus::Error,
                0,
                ParseError::InvalidHeader};
        }

        request_.metaData.contentLength = *contentLength;

        if (remaining.size() < *contentLength)
        {
            return {
                ParseStatus::NeedMoreData,
                0,
                ParseError::None};
        }

        request_.body = remaining.substr(0, *contentLength);
        bytes_consumed += *contentLength;

        return {
            ParseStatus::Complete,
            bytes_consumed,
            ParseError::None};
    }
    if (transfer_encoding_header_it != request_.headers.end())
    {
        auto encodings = parse_transfer_encoding(
            transfer_encoding_header_it->value);

        if (!encodings)
            return {ParseStatus::Error, 0, encodings.error()};

        request_.metaData.transferEncodings = std::move(*encodings);

        // Currently only support plain chunked encoding.
        const auto &codings = request_.metaData.transferEncodings;

        if (codings.size() != 1 ||
            codings.front() != TransferEncoding::Chunked)
        {
            // TODO: UnsupportedTransferEncoding (501).
            return {ParseStatus::Error, 0, ParseError::InvalidHeader};
        }

        auto chunked = parse_chunked_body(remaining);

        if (!chunked)
            return {ParseStatus::Error, 0, chunked.error()};

        if (!chunked->has_value())
            return {ParseStatus::NeedMoreData, 0, ParseError::None};

        auto &result = chunked->value();

        request_.body = std::move(result.body);
        bytes_consumed += result.bytesConsumed;

        return {
            ParseStatus::Complete,
            bytes_consumed,
            ParseError::None};
    }
    return {ParseStatus::Complete, bytes_consumed, ParseError::None};
}
