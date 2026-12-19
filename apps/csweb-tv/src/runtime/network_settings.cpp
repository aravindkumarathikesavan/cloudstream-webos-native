// SPDX-License-Identifier: GPL-3.0-or-later
#include "runtime/network_settings.hpp"

#include "wnk/log.hpp"
#include "wnk/net/http.hpp"

namespace csweb::runtime {

namespace {
constexpr const char *kCat = "csweb";
}

nlohmann::json dns_request(int dns_value) { return {{"op", "network"}, {"dns", dns_value}}; }

void set_media_dns(int dns_value) {
    // Match the URLs in the packaged CloudStream DohProviders.kt, including its unused slot 3.
    static const char *const endpoints[] = {
        "", "https://dns.google/dns-query", "https://cloudflare-dns.com/dns-query", "",
        "https://dns.adguard.com/dns-query", "https://resolver2.dns.watch/dns-query",
        "https://dns.quad9.net/dns-query", "https://doh.dns.sb/dns-query", "https://private.canadianshield.cira.ca/dns-query"
    };
    wnk::net::set_media_doh(dns_value >= 0 && dns_value < 9 ? endpoints[dns_value] : "");
}

void send_dns(RuntimeClient &rt, int dns_value) {
    set_media_dns(dns_value);
    rt.request(dns_request(dns_value), nullptr, [dns_value](bool ok, const std::string &error) {
        if (ok) WNK_LOGI(kCat, "runtime: DNS over HTTPS %d applied", dns_value);
        else WNK_LOGW(kCat, "runtime: DNS over HTTPS %d not applied: %s", dns_value, error.c_str());
    });
}

}  // namespace csweb::runtime
