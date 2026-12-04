#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>

class BrokerAddress
{
public:
    BrokerAddress(std::string host, int port)
        : host_(std::move(host)), port_(port)
    {
    }

    const std::string& host() const
    {
        return host_;
    }

    int port() const
    {
        return port_;
    }

    static bool validPort(int port)
    {
        return port >= 1 && port <= 65535;
    }

    static std::array<std::string, 4> ipv4Octets(const std::string& host)
    {
        std::array<std::string, 4> octets;
        std::size_t start = 0;
        for (std::size_t i = 0; i < octets.size(); ++i)
        {
            const auto next = host.find('.', start);
            const bool last = i + 1 == octets.size();
            if ((next == std::string::npos) != last)
            {
                return {};
            }
            auto part = host.substr(start, last ? std::string::npos : next - start);
            if (part.empty() || part.size() > 3 || !std::all_of(part.begin(), part.end(), isDigit)
                || std::stoi(part) > 255)
            {
                return {};
            }
            octets[i] = std::move(part);
            if (!last)
            {
                start = next + 1;
            }
        }
        return octets;
    }

    static bool validFallbackHost(const std::string& host)
    {
        if (host.empty())
        {
            return true;
        }
        if (std::all_of(host.begin(), host.end(), [](char c) { return isDigit(c) || c == '.'; }))
        {
            return !ipv4Octets(host).front().empty();
        }

        // A trailing dot is valid for a fully qualified DNS name.
        const std::size_t end = host.size() - (host.back() == '.' ? 1 : 0);
        if (end == 0 || end > 253)
        {
            return false;
        }
        std::size_t labelStart = 0;
        for (std::size_t i = 0; i <= end; ++i)
        {
            if (i == end || host[i] == '.')
            {
                if (i == labelStart || i - labelStart > 63 || host[labelStart] == '-' || host[i - 1] == '-')
                {
                    return false;
                }
                labelStart = i + 1;
            }
            else if (!isDnsLabelCharacter(host[i]))
            {
                return false;
            }
        }
        return true;
    }

    bool operator==(const BrokerAddress& other) const
    {
        return host_ == other.host_ && port_ == other.port_;
    }

    bool operator!=(const BrokerAddress& other) const
    {
        return !(*this == other);
    }

private:
    static bool isDigit(char c)
    {
        return c >= '0' && c <= '9';
    }

    static bool isDnsLabelCharacter(char c)
    {
        return isDigit(c) || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '-';
    }

    std::string host_;
    int port_;
};
