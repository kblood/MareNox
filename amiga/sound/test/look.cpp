// Adds a read-only timing report order to the CI Amiga harness.
#include "look.h"

struct SoundLook : Look {
    using Look::Look;

    bool order(const std::string &name, std::istream &args, const std::string &) override {
        if (name != "sound") return false;
        int count;
        if (!(args >> count) || count < 1 || count > 40 || !there() || word(8) != 1)
            throw std::runtime_error("no completed sound timing report");
        std::cout << "timer calibration " << word(9 + 5 * count) << std::endl;
        for (int i = 0; i < count; ++i) {
            int at = 9 + 5 * i;
            std::cout << "sound " << word(at) << " " << word(at+1) << " "
                      << number(at+2) << " " << word(at+4) << std::endl;
        }
        return true;
    }
};

int main(int argc, char **argv) { return look<SoundLook>(argc, argv); }
