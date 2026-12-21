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

constexpr std::size_t maxHeaderBytes = 64 * 1024;
constexpr std::size_t maxBodyBytes = 10 * 1024 * 1024;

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

std::optional<std::size_t> parse_size(std::string_view value, int base)
{
    std::size_t size{};
    const auto end = value.data() + value.size();
    auto [ptr, ec] = std::from_chars(value.data(), end, size, base);
    if (ec != std::errc{} || ptr != end)
        return std::nullopt;
    return size;
}

bool invalid_control(unsigned char c)
{
    return c < 0x20 || c == 0x7f;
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
    if (std::ranges::any_of(value, [](unsigned char c)
                            { return c != '\t' && invalid_control(c); }))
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

std::expected<RequestLine, ParseError> HttpParser::parse_request_line(std::string_view line)
{

    auto sections = line | std::views::split(' ');
    if (auto count = std::ranges::distance(sections); count != 3)
        return std::unexpected(ParseError::InvalidRequestLine);

    auto it = sections.begin();
    auto end = sections.end();

    RequestLine requestLine{};

    std::string_view methodToken, targetToken, versionToken;

    if (it != end)
    {
        methodToken = std::string_view(*it++);
        if (const auto method = get_method_from_string(methodToken); method != Method::Unknown)
        {
            requestLine.method = method;
            requestLine.methodToken = methodToken;
        }
        else
            return std::unexpected(ParseError::InvalidMethod);
    }

    if (it != end)
    {
        targetToken = std::string_view(*it++);
        if (!targetToken.starts_with('/') || targetToken.contains('#') ||
            std::ranges::any_of(targetToken, invalid_control))
        {
            // for now only support origin-form
            return std::unexpected(ParseError::InvalidTarget);
        }
        requestLine.target = targetToken;
        auto [path, query] = parse_target(targetToken);
        if (path.empty())
            return std::unexpected(ParseError::InvalidPath);
        requestLine.path = path;
        requestLine.query = query;
    }

    if (it != end)
    {
        versionToken = std::string_view(*it++);
        if (const auto parsed_version = parse_version(versionToken);
            parsed_version && parsed_version->major == 1 && parsed_version->minor <= 1)
            requestLine.version = *parsed_version;
        else
            return std::unexpected(ParseError::UnsupportedVersion);
    }

    return requestLine;
}

Request HttpParser::takeRequest()
{
    return std::move(request_);
}

void HttpParser::reset()
{
    state_ = ParserState::RequestLine;
    request_ = {};
    remaining_ = 0;
    headerBytesRead_ = 0;
    error_ = ParseError::None;
}

ParseError HttpParser::finish_headers()
{
    const bool http11 = request_.requestLine.version.minor == 1;
    bool hasHost = false;
    request_.metaData.keepAlive = http11;

    for (const auto &[name, value] : request_.headers)
    {
        if (name == "host")
        {
            if (hasHost || value.empty() || value.find_first_of(" \t,") != std::string::npos)
                return ParseError::InvalidHeader;
            hasHost = true;
        }
        else if (name == "content-length")
        {
            if (request_.metaData.contentLength || !request_.metaData.transferEncodings.empty())
                return ParseError::AmbiguousFraming;
            auto size = parse_size(value, 10);
            if (!size)
                return ParseError::InvalidContentLength;
            if (*size > maxBodyBytes)
                return ParseError::BodyTooLarge;
            request_.metaData.contentLength = *size;
        }
        else if (name == "transfer-encoding")
        {
            if (request_.metaData.contentLength || !request_.metaData.transferEncodings.empty())
                return ParseError::AmbiguousFraming;
            if (!http11)
                return ParseError::InvalidTransferEncoding;
            auto encodings = parse_transfer_encoding(value);
            if (!encodings)
                return encodings.error();
            if (encodings->size() != 1)
                return ParseError::UnsupportedTransferEncoding;
            request_.metaData.transferEncodings = std::move(*encodings);
        }
        else if (name == "connection")
        {
            for (auto token : value | std::views::split(','))
                if (iequals(trim_ows(std::string_view(token)), "close"))
                    request_.metaData.keepAlive = false;
        }
    }

    if (http11 && !hasHost)
        return ParseError::MissingHost;

    remaining_ = request_.metaData.contentLength.value_or(0);
    if (!request_.metaData.transferEncodings.empty())
        state_ = ParserState::ChunkSize;
    else
        state_ = remaining_ ? ParserState::FixedBody : ParserState::Complete;
    return ParseError::None;
}

ParseResult HttpParser::parse(std::span<const char> data)
{
    std::string_view input(data.data(), data.size());
    std::size_t consumed = 0;
    auto fail = [&](ParseError error)
    {
        state_ = ParserState::Error;
        error_ = error;
        return ParseResult{ParseStatus::Error, consumed, error};
    };

    while (true)
    {
        if (state_ == ParserState::Complete)
            return {ParseStatus::Complete, consumed};
        if (state_ == ParserState::Error)
            return {ParseStatus::Error, consumed, error_};
        if (input.empty())
            return {ParseStatus::NeedMoreData, consumed};

        if (state_ == ParserState::FixedBody || state_ == ParserState::ChunkData)
        {
            const auto count = std::min(remaining_, input.size());
            request_.body.append(input.substr(0, count));
            input.remove_prefix(count);
            consumed += count;
            remaining_ -= count;
            if (!remaining_)
                state_ = state_ == ParserState::FixedBody ? ParserState::Complete
                                                          : ParserState::ChunkDataEnd;
            continue;
        }

        if (state_ == ParserState::ChunkDataEnd)
        {
            if (input.front() != '\r' || (input.size() >= 2 && input[1] != '\n'))
                return fail(ParseError::InvalidTransferEncoding);
            if (input.size() < 2)
                return {ParseStatus::NeedMoreData, consumed};
            input.remove_prefix(2);
            consumed += 2;
            state_ = ParserState::ChunkSize;
            continue;
        }

        // Leave incomplete lines in the caller's buffer, including a split CRLF.
        const auto end = input.find("\r\n");
        const auto limit = state_ == ParserState::ChunkSize ? maxHeaderBytes
                                                           : maxHeaderBytes - headerBytesRead_;
        if ((end == input.npos ? input.size() : end + 2) > limit)
            return fail(ParseError::HeadersTooLarge);
        if (end == input.npos)
            return {ParseStatus::NeedMoreData, consumed};

        const auto line = input.substr(0, end);
        if (state_ == ParserState::RequestLine || state_ == ParserState::Headers ||
            state_ == ParserState::Trailers)
            headerBytesRead_ += end + 2;

        switch (state_)
        {
        case ParserState::RequestLine:
        {
            auto result = parse_request_line(line);
            if (!result)
                return fail(result.error());
            request_.requestLine = std::move(*result);
            state_ = ParserState::Headers;
            break;
        }
        case ParserState::Headers:
        case ParserState::Trailers:
        {
            if (line.empty())
            {
                if (state_ == ParserState::Trailers)
                    state_ = ParserState::Complete;
                else if (auto error = finish_headers(); error != ParseError::None)
                    return fail(error);
                break;
            }
            auto header = parse_header(line);
            if (!header)
                return fail(header.error());
            if (state_ == ParserState::Headers)
                request_.headers.push_back(std::move(*header));
            else if (header->name == "host" || header->name == "content-length" ||
                     header->name == "transfer-encoding")
                return fail(ParseError::InvalidTransferEncoding);
            break;
        }
        case ParserState::ChunkSize:
        {
            auto size = parse_size(line, 16);
            if (!size)
                return fail(ParseError::InvalidTransferEncoding);
            if (*size > maxBodyBytes - request_.body.size())
                return fail(ParseError::BodyTooLarge);
            remaining_ = *size;
            state_ = remaining_ ? ParserState::ChunkData : ParserState::Trailers;
            break;
        }
        default:
            return fail(ParseError::InvalidRequestLine);
        }

        input.remove_prefix(end + 2);
        consumed += end + 2;
    }
}
