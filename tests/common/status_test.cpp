#include <gtest/gtest.h>

#include <string>

#include "common/status.h"

namespace webserver::common
{

TEST(StatusTest, DefaultIsOk)
{
    Status s;
    EXPECT_TRUE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::OK);
    EXPECT_EQ(s.message(), "");
    EXPECT_EQ(s.toString(), "OK");
}

TEST(StatusTest, FactoryMethodsSetCodeAndMessage)
{
    const Status s = Status::InvalidArgument("bad");
    EXPECT_FALSE(s.ok());
    EXPECT_EQ(s.code(), StatusCode::INVALID_ARGUMENT);
    EXPECT_EQ(s.message(), "bad");
    EXPECT_NE(s.toString().find("bad"), std::string::npos);
}

TEST(StatusTest, CopyAndMove)
{
    Status a = Status::NetworkError("net");
    Status b = a;
    EXPECT_EQ(b.code(), StatusCode::NETWORK_ERROR);
    EXPECT_EQ(b.message(), "net");

    Status c = std::move(a);
    EXPECT_EQ(c.code(), StatusCode::NETWORK_ERROR);
    EXPECT_EQ(c.message(), "net");
}

TEST(StatusTest, ToStringIncludesCategory)
{
    const Status s = Status::HttpParseError("oops");
    const std::string str = s.toString();
    EXPECT_NE(str.find("HTTP"), std::string::npos);
    EXPECT_NE(str.find("oops"), std::string::npos);
}

} // namespace webserver::common
