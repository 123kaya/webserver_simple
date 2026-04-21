#include <gtest/gtest.h>

#include <string>

#include "http/http_router.h"

namespace webserver::http
{

TEST(HttpRouterTest, FindReturnsHandler)
{
    HttpRouter router;
    router.addRoute("/x",
                    [](const HttpRequest &, HttpResponse *resp)
                    {
                        resp->setStatusCode(HttpResponse::StatusCode::k200Ok);
                        resp->setBody("ok");
                    });

    auto h = router.find("/x");
    ASSERT_TRUE(static_cast<bool>(h));

    HttpRequest req;
    HttpResponse resp;
    h(req, &resp);
    EXPECT_EQ(resp.statusCode(), HttpResponse::StatusCode::k200Ok);
    EXPECT_NE(resp.toString().find("ok"), std::string::npos);
}

TEST(HttpRouterTest, FindMissingReturnsEmpty)
{
    HttpRouter router;
    auto h = router.find("/missing");
    EXPECT_FALSE(static_cast<bool>(h));
}

} // namespace webserver::http
