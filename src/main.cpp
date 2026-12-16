#include "Server.hpp"
#include "http/Response.hpp"
#include "http/Request.hpp"
#include "http/Response.hpp"
#include "net/Router.hpp"

int main()
{
    Router router;

    router.add(
        Method::Get,
        "/",
        []([[maybe_unused]] const Request &request) -> Response
        {
            return Response{
                .version = {1, 1},
                .status = StatusCode::Ok,
                .headers = {
                    {"Content-Type", "text/plain"}},
                .metaData = {},
                .body = "Hello World!"};
        });

    router.add(
        Method::Post,
        "/echo",
        [](const Request &request) -> Response
        {
            return Response{
                .version = {1, 1},
                .status = StatusCode::Ok,
                .headers = {
                    {"Content-Type", "application/octet-stream"}},
                .metaData = {},
                .body = request.body};
        });
    Server server{8080, router};

    server.run();
    server.stop();
}