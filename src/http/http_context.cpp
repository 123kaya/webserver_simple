#include "http/http_context.h"

#include <algorithm>

#include "net/buffer.h"

namespace webserver::http
{

bool HttpContext::parseRequest(webserver::net::Buffer *buffer)
{
    while (true)
    {
        if (state_ == ParseState::kExpectBody)
        {
            if (buffer->readableBytes() < content_length_)
            {
                return true;
            }
            request_.setBody(std::string(buffer->peek(), content_length_));
            buffer->retrieve(content_length_);
            state_ = ParseState::kGotAll;
            return true;
        }

        const char *crlf = findCRLF(buffer->peek(), buffer->readableBytes());
        if (crlf == nullptr)
        {
            return true;
        }

        const size_t line_len = static_cast<size_t>(crlf - buffer->peek());
        std::string line(buffer->peek(), line_len);
        buffer->retrieve(line_len + 2);

        if (state_ == ParseState::kExpectRequestLine)
        {
            if (!parseRequestLine(line, &request_))
            {
                return false;
            }
            state_ = ParseState::kExpectHeaders;
            continue;
        }

        if (state_ == ParseState::kExpectHeaders)
        {
            if (line.empty())
            {
                content_length_ = request_.contentLength();
                if (content_length_ > 0)
                {
                    state_ = ParseState::kExpectBody;
                    continue;
                }
                state_ = ParseState::kGotAll;
                return true;
            }

            const auto colon = line.find(':');
            if (colon != std::string::npos)
            {
                request_.addHeader(line.substr(0, colon), line.substr(colon + 1));
            }
            continue;
        }

        if (state_ == ParseState::kGotAll)
        {
            return true;
        }
    }
}

void HttpContext::reset()
{
    state_ = ParseState::kExpectRequestLine;
    request_.reset();
    content_length_ = 0;
}

const char *HttpContext::findCRLF(const char *data, const size_t len)
{
    if (len < 2)
    {
        return nullptr;
    }
    for (size_t i = 0; i + 1 < len; ++i)
    {
        if (data[i] == '\r' && data[i + 1] == '\n')
        {
            return data + i;
        }
    }
    return nullptr;
}

bool HttpContext::parseRequestLine(const std::string &line, HttpRequest *req)
{
    const auto first_space = line.find(' ');
    if (first_space == std::string::npos)
    {
        return false;
    }
    const auto second_space = line.find(' ', first_space + 1);
    if (second_space == std::string::npos)
    {
        return false;
    }

    const std::string method = line.substr(0, first_space);
    const std::string path = line.substr(first_space + 1, second_space - first_space - 1);
    const std::string version = line.substr(second_space + 1);

    req->setMethod(method);
    req->setPath(path);
    req->setVersion(version);
    return req->method() != HttpRequest::Method::kUnknown && (version == "HTTP/1.0" || version == "HTTP/1.1");
}

} // namespace webserver::http

