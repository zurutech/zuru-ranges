// Branches on an uninitialised element reached through a view: MSan must report it. A build
// whose sanitizer flags do not reach the targets exits 0, without a report.
#include "zr/ranges.h"

#include <memory>
#include <span>

int main(int argc, char**) {
    const std::unique_ptr<int[]> storage(new int[2]);
    storage[0] = 0;
    for (const int value : std::span<const int>(storage.get(), 2) | zr::ranges::views::drop(argc)) {
        if (value != 0) {
            return 0;
        }
    }
    return 0;
}
