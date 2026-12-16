#include "http/Session.hpp"
#include "http/Serializer.hpp"
#include "net/Router.hpp"
#include "app/Connection.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"
#include <print>

HttpSession::HttpSession(Connection &connection, Router &router)
    : connection_(connection), router_(router), parser_()
{
}

void HttpSession::handleParseError(ParseError error)
{
    std::println("{}", static_cast<int>(error));
}

void HttpSession::prepareResponse(
    Response &response,
    const Request &request)
{
    response.version = request.version;

    response.metaData.keepAlive =
        request.metaData.keepAlive &&
        response.metaData.keepAlive;

    const auto status = static_cast<int>(response.status);

    const bool bodyForbidden =
        (status >= 100 && status < 200) ||
        status == 204 ||
        status == 304;

    const bool successfulConnect =
        request.method == Method::Connect &&
        status >= 200 && status < 300;

    response.metaData.sendBody =
        request.method != Method::Head &&
        !bodyForbidden &&
        !successfulConnect;

    if (bodyForbidden || successfulConnect)
    {
        response.metaData.contentLength.reset();
    }
    else
    {
        response.metaData.contentLength =
            response.body.size();
    }
}

void HttpSession::onData(Buffer &input)
{
    while (!input.empty())
    {
        auto result = parser_.parse(input.readable());

        if (result.status == ParseStatus::NeedMoreData)
        {
            input.consume(result.bytesConsumed);
            return;
        }

        if (result.status == ParseStatus::Error)
        {
            handleParseError(result.error);
            connection_.close_after_write();
            return;
        }

        input.consume(result.bytesConsumed);

        auto request = parser_.takeRequest();
        auto response = router_.dispatch(request);

        prepareResponse(response, request);

        connection_.queue_write(
            HttpSerializer::serialize(response));

        parser_.reset();

        if (!response.metaData.keepAlive)
        {
            connection_.close_after_write();
            return;
        }
    }
}