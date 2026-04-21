#include <gtest/gtest.h>

#include <string>

#include "http/http_response.h"

namespace webserver::http
{

TEST(HttpResponseTest, ToStringContainsStatusHeadersAndBody)
{
    HttpResponse resp;
    resp.setStatusCode(HttpResponse::StatusCode::k200Ok);
    resp.setContentType("text/plain");
    resp.setBody("abc");

    const std::string out = resp.toString();
    EXPECT_NE(out.find("HTTP/1.1 200 OK\r\n"), std::string::npos);
    EXPECT_NE(out.find("Content-Length: 3\r\n"), std::string::npos);
    EXPECT_NE(out.find("Content-Type: text/plain\r\n"), std::string::npos);
    EXPECT_NE(out.find("\r\n\r\nabc"), std::string::npos);
}

TEST(HttpResponseTest, CloseConnectionHeader)
{
    HttpResponse resp;
    resp.setCloseConnection(true);
    resp.setBody("");
    const std::string out = resp.toString();
    EXPECT_NE(out.find("Connection: close\r\n"), std::string::npos);
}

} // namespace webserver::http
