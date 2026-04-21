#include <gtest/gtest.h>

#include "http/http_request.h"

namespace webserver::http
{

TEST(HttpRequestTest, HeaderCaseInsensitiveAndKeepAlive)
{
    HttpRequest req;
    req.setMethod("GET");
    req.setPath("/");
    req.setVersion("HTTP/1.1");
    req.addHeader("Connection", "close");
    EXPECT_FALSE(req.keepAlive());

    req.reset();
    req.setMethod("GET");
    req.setPath("/");
    req.setVersion("HTTP/1.1");
    req.addHeader("connection", "Keep-Alive");
    EXPECT_TRUE(req.keepAlive());
    EXPECT_EQ(req.getHeader("CONNECTION"), "Keep-Alive");
}

TEST(HttpRequestTest, ContentLengthParsing)
{
    HttpRequest req;
    req.setVersion("HTTP/1.1");
    req.addHeader("Content-Length", " 5 ");
    EXPECT_EQ(req.contentLength(), 5u);
}

} // namespace webserver::http
