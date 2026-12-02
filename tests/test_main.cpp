// Runs every registered test. Optional argument: substring filter on test names.
#include <cstring>
#include <exception>
#include <iostream>

#include "test_framework.hpp"

int main(int argc, char** argv) {
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int passed = 0;
    int failed = 0;

    for (const mtest::TestCase& t : mtest::registry()) {
        if (filter && std::strstr(t.name, filter) == nullptr) continue;
        try {
            t.fn();
            ++passed;
            std::cout << "[ PASS ] " << t.name << '\n';
        } catch (const mtest::Failure& f) {
            ++failed;
            std::cout << "[ FAIL ] " << t.name << "\n    " << f.message << '\n';
        } catch (const std::exception& e) {
            ++failed;
            std::cout << "[ FAIL ] " << t.name << "\n    unexpected exception: " << e.what() << '\n';
        }
    }

    std::cout << "\n" << passed << " passed, " << failed << " failed, " << mtest::checkCount()
              << " checks\n";
    return failed == 0 ? 0 : 1;
}
