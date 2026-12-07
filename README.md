# Sauti Pro for C++

Send SMS, WhatsApp and one-time codes from C++17. Uses libcurl and nlohmann/json (fetched automatically if you don't have it).

## Add it to your project

```cmake
include(FetchContent)
FetchContent_Declare(sautipro GIT_REPOSITORY https://github.com/Sauti-Pro/sautiprocpp.git GIT_TAG main)
FetchContent_MakeAvailable(sautipro)
target_link_libraries(your_app PRIVATE sautipro::sautipro)
```

You need libcurl installed: `apt install libcurl4-openssl-dev`, `brew install curl`, or `vcpkg install curl` on Windows.

Get an API key from **Developers > API keys** in your Sauti Pro portal.

```cpp
#include <sautipro/client.hpp>

sautipro::Client sp(std::getenv("SAUTIPRO_API_KEY"));

sp.sms("254712345678", "Your order has shipped", {{"sender_id", "ACMEFOODS"}});
sp.whatsapp("SP_WP_7K2M", "254712345678", "Hello from Acme Foods");
sp.notify("254712345678", "Your appointment is at 10am"); // WhatsApp, else SMS
```

Results are `nlohmann::json`, exactly as the API returns them.

## One-time codes

```cpp
auto otp = sp.send_otp("254712345678", {{"channel", "auto"}});
// later, when the user types the code
if (sp.check_otp(otp["otp_id"].get<std::string>(), code)) { /* verified */ }
```

## Send later, or price it first

```cpp
sp.sms("254712345678", "Happy holidays!", {{"send_at", "2026-12-24T09:00:00+03:00"}});
sp.sms("254712345678", "Test", {{"dry_run", true}}); // price and checks, nothing sent
sp.scheduled();
sp.cancel_scheduled("SCH01J...");
```

## Errors

```cpp
try { sp.sms(to, text); }
catch (const sautipro::Error& e) { std::cerr << e.code() << " " << e.http_status() << " " << e.what(); }
```

One `Client` per thread. Any endpoint in the API reference works through `get()` and `post()`. If your provider gave you their own address: `sautipro::Client sp(key, "https://their-domain");`.

Full reference: https://www.sautipro.co.ke/developers
