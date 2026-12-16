#pragma once

#include "Request.hpp"
#include "Response.hpp"

class HttpSerializer
{
public:
    static std::string serialize(
        const Response &response);
};