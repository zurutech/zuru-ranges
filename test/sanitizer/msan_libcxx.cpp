// Formats a double through a stream. The stream's state and the digits are written inside
// libc++.so, so MSan reads them as uninitialised unless that library is built with MSan
// (scripts/build_libcxx.sh).
#include <sstream>
#include <string>

int main() {
    std::ostringstream out;
    out << 1.5;
    return out.good() && out.str() == "1.5" ? 0 : 1;
}
