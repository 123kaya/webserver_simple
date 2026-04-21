#include <gtest/gtest.h>

#include "http/http_context.h"
#include "net/buffer.h"

namespace webserver::http
{

TEST(HttpContextTest, ParseGetRequestIncrementally)
{
    webserver::net::Buffer buf;
    HttpContext ctx;

    buf.append("GET /welcome.html HTTP/1.1\r\nHost: x\r\n");
    ASSERT_TRUE(ctx.parseRequest(&buf));
    EXPECT_FALSE(ctx.gotAll());

    buf.append("Connection: keep-alive\r\n\r\n");
    ASSERT_TRUE(ctx.parseRequest(&buf));
    ASSERT_TRUE(ctx.gotAll());
    EXPECT_EQ(ctx.request().path(), "/welcome.html");
    EXPECT_TRUE(ctx.request().keepAlive());
}

TEST(HttpContextTest, ParsePostWithBody)
{
    webserver::net::Buffer buf;
    HttpContext ctx;

    buf.append("POST /echo HTTP/1.1\r\nHost: x\r\nContent-Length: 5\r\n\r\nhe");
    ASSERT_TRUE(ctx.parseRequest(&buf));
    EXPECT_FALSE(ctx.gotAll());

    buf.append("llo");
    ASSERT_TRUE(ctx.parseRequest(&buf));
    ASSERT_TRUE(ctx.gotAll());
    EXPECT_EQ(ctx.request().body(), "hello");
}

TEST(HttpContextTest, RejectInvalidRequestLine)
{
    webserver::net::Buffer buf;
    HttpContext ctx;
    buf.append("BADLINE\r\n\r\n");
    EXPECT_FALSE(ctx.parseRequest(&buf));
}

} // namespace webserver::http
