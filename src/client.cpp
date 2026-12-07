#include "sautipro/client.hpp"

#include <curl/curl.h>

#include <memory>
#include <mutex>

namespace sautipro {

namespace {

size_t write_body(char* data, size_t size, size_t count, void* out) {
    static_cast<std::string*>(out)->append(data, size * count);
    return size * count;
}

std::string escape(CURL* curl, const std::string& s) {
    std::unique_ptr<char, decltype(&curl_free)> e(curl_easy_escape(curl, s.c_str(), static_cast<int>(s.size())), curl_free);
    return e ? std::string(e.get()) : std::string();
}

void global_init() {
    static std::once_flag once;
    std::call_once(once, [] { curl_global_init(CURL_GLOBAL_DEFAULT); });
}

}  // namespace

Client::Client(std::string api_key, std::string base_url, long timeout_seconds)
    : api_key_(std::move(api_key)), base_url_(std::move(base_url)), timeout_(timeout_seconds) {
    if (api_key_.empty()) throw std::invalid_argument("sautipro: an API key is required");
    while (!base_url_.empty() && base_url_.back() == '/') base_url_.pop_back();
    global_init();
}

json Client::merge(json base, const json& options) {
    if (options.is_object()) base.update(options);
    return base;
}

json Client::sms(const std::string& to, const std::string& message, const json& options) {
    return post("/api/sms/send", merge({{"to", to}, {"message", message}}, options));
}

json Client::whatsapp(const std::string& session_id, const std::string& to, const std::string& message, const json& options) {
    return post("/api/whatsapp/send", merge({{"session_id", session_id}, {"to", to}, {"message", message}}, options));
}

json Client::whatsapp_media(const std::string& session_id, const std::string& to, const std::string& type, const std::string& url, const json& options) {
    return post("/api/whatsapp/send-media", merge({{"session_id", session_id}, {"to", to}, {"type", type}, {"url", url}}, options));
}

json Client::notify(const std::string& to, const std::string& message, const json& options) {
    return post("/api/notifications/send", merge({{"to", to}, {"message", message}}, options));
}

json Client::send_otp(const std::string& to, const json& options) {
    return post("/api/otp/send", merge({{"to", to}}, options));
}

json Client::verify_otp(const std::string& otp_id_or_phone, const std::string& code) {
    const bool is_id = otp_id_or_phone.size() > 3 && (otp_id_or_phone.rfind("OTP", 0) == 0 || otp_id_or_phone.rfind("otp", 0) == 0);
    return post("/api/otp/verify", {{is_id ? "otp_id" : "to", otp_id_or_phone}, {"code", code}});
}

bool Client::check_otp(const std::string& otp_id_or_phone, const std::string& code) {
    try {
        return verify_otp(otp_id_or_phone, code).value("verified", false);
    } catch (const Error& e) {
        if (e.code().rfind("otp_", 0) == 0) return false;
        throw;
    }
}

json Client::scheduled(const std::map<std::string, std::string>& query) { return get("/api/scheduled/list", query); }
json Client::balance() { return get("/api/account/balance"); }
json Client::account() { return get("/api/account/details"); }

json Client::cancel_scheduled(const std::string& scheduled_id) {
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    return post("/api/scheduled/cancel/" + escape(curl.get(), scheduled_id));
}

json Client::get(const std::string& path, const std::map<std::string, std::string>& query) {
    std::string p = path;
    if (!query.empty()) {
        std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
        char sep = '?';
        for (const auto& [k, v] : query) {
            p += sep + escape(curl.get(), k) + "=" + escape(curl.get(), v);
            sep = '&';
        }
    }
    return request("GET", p, nullptr);
}

json Client::post(const std::string& path, const json& body) { return request("POST", path, &body); }

json Client::request(const std::string& method, const std::string& path, const json* body) {
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    if (!curl) throw Error("Could not start an HTTP request");

    const std::string url = base_url_ + (path.empty() || path[0] != '/' ? "/" : "") + path;
    const std::string payload = body ? body->dump() : std::string();
    std::string answer;

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, ("X-API-Key: " + api_key_).c_str());
    headers = curl_slist_append(headers, "Accept: application/json");
    headers = curl_slist_append(headers, "Content-Type: application/json");
    std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> header_guard(headers, curl_slist_free_all);

    curl_easy_setopt(curl.get(), CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl.get(), CURLOPT_USERAGENT, (std::string("sautipro-cpp/") + version).c_str());
    curl_easy_setopt(curl.get(), CURLOPT_TIMEOUT, timeout_);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_body);
    curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &answer);
    if (method == "POST") {
        curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
        curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, payload.c_str());
        curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
    }

    const CURLcode rc = curl_easy_perform(curl.get());
    if (rc != CURLE_OK) throw Error(std::string("Could not reach Sauti Pro: ") + curl_easy_strerror(rc));

    long status = 0;
    curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &status);

    json parsed = json::parse(answer, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object())
        throw Error("Unexpected response (HTTP " + std::to_string(status) + ")", status);

    const bool failed = parsed.contains("success") && parsed["success"].is_boolean() && !parsed["success"].get<bool>();
    if (status >= 400 || failed) {
        auto str = [&](const char* k) { return parsed.contains(k) && parsed[k].is_string() ? parsed[k].get<std::string>() : std::string(); };
        std::string message = str("error");
        if (message.empty()) message = str("message");
        if (message.empty()) message = "Request failed (HTTP " + std::to_string(status) + ")";
        throw Error(message, status, str("status"), parsed);
    }
    return parsed;
}

}  // namespace sautipro
