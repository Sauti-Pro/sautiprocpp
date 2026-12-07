#pragma once

#include <map>
#include <optional>
#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

namespace sautipro {

using json = nlohmann::json;

/// The API said no, or could not be reached. code() is the API's status, e.g. insufficient_balance.
class Error : public std::runtime_error {
public:
    Error(const std::string& message, long http_status = 0, std::string code = "", json response = json::object())
        : std::runtime_error(message), http_status_(http_status), code_(std::move(code)), response_(std::move(response)) {}

    long http_status() const { return http_status_; }
    const std::string& code() const { return code_; }
    const json& response() const { return response_; }
    /// Seconds to wait before trying again, when the API says.
    std::optional<int> retry_after() const {
        if (response_.is_object() && response_.contains("retry_after") && response_["retry_after"].is_number())
            return response_["retry_after"].get<int>();
        return std::nullopt;
    }

private:
    long http_status_;
    std::string code_;
    json response_;
};

/// Sauti Pro API client. Not thread-safe per instance: use one per thread.
///
///   sautipro::Client sp("SP-your-key");
///   sp.sms("254712345678", "Your order has shipped", {{"sender_id", "ACMEFOODS"}});
class Client {
public:
    static constexpr const char* version = "1.0.0";

    explicit Client(std::string api_key, std::string base_url = "https://api.sautipro.co.ke", long timeout_seconds = 30);

    // SMS and WhatsApp. options: sender_id, send_at (ISO date, up to 90 days ahead), dry_run
    json sms(const std::string& to, const std::string& message, const json& options = json::object());
    json whatsapp(const std::string& session_id, const std::string& to, const std::string& message, const json& options = json::object());
    /// type: image, video, audio or document
    json whatsapp_media(const std::string& session_id, const std::string& to, const std::string& type, const std::string& url, const json& options = json::object());
    /// WhatsApp first, SMS if WhatsApp can't. options: sender_id, whatsapp_session_id
    json notify(const std::string& to, const std::string& message, const json& options = json::object());

    // One-time codes. options: channel (auto|whatsapp|sms|voice), length, expiry_minutes, message, sender_id, session_id, reference
    json send_otp(const std::string& to, const json& options = json::object());
    /// Pass the otp_id from send_otp(), or the phone number. Throws for a wrong or expired code.
    json verify_otp(const std::string& otp_id_or_phone, const std::string& code);
    /// true or false instead of throwing for a wrong, expired or used code.
    bool check_otp(const std::string& otp_id_or_phone, const std::string& code);

    // Scheduled and account
    json scheduled(const std::map<std::string, std::string>& query = {});
    json cancel_scheduled(const std::string& scheduled_id);
    json balance();
    json account();

    // Anything else in the API reference
    json get(const std::string& path, const std::map<std::string, std::string>& query = {});
    json post(const std::string& path, const json& body = json::object());

private:
    json request(const std::string& method, const std::string& path, const json* body);
    static json merge(json base, const json& options);

    std::string api_key_;
    std::string base_url_;
    long timeout_;
};

}  // namespace sautipro
