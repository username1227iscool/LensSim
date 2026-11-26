#include "TestFramework.h"

int main() {
    for (auto& c : test::Registry()) {
        std::printf("[ RUN ] %s\n", c.name);
        c.fn();
    }
    std::printf("\n%s (%d failure%s)\n", test::Failures() ? "FAILED" : "ALL PASSED",
                test::Failures(), test::Failures() == 1 ? "" : "s");
    return test::Failures() ? 1 : 0;
}
