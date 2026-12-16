#pragma once

#include "http/Parser.hpp"

class Connection;
class Router;
class Buffer;
struct Response;
struct Request;

class HttpSession
{
public:
    HttpSession(Connection &connection, Router &router);

    void onData(Buffer &input);
    void prepareResponse(
        Response &response,
        const Request &request);

private:
    void handleParseError(ParseError error);

    Connection &connection_;
    Router &router_;
    HttpParser parser_;
};