#include <cstdlib>
#include <iostream>

#include "sautipro/client.hpp"

int main() {
    const char* key = std::getenv("SAUTIPRO_API_KEY");
    if (!key) {
        std::cerr << "Set SAUTIPRO_API_KEY\n";
        return 1;
    }
    sautipro::Client sp(key);
    try {
        auto quote = sp.sms("254712345678", "Hello from C++", {{"dry_run", true}});
        std::cout << quote.dump(2) << "\n";
    } catch (const sautipro::Error& e) {
        std::cerr << e.code() << " (" << e.http_status() << "): " << e.what() << "\n";
        return 1;
    }
}
