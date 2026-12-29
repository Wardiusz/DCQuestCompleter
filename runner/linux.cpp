#include <cstdio>

int main() {
    // QProcess owns the write end of stdin. EOF also stops us if the GUI exits unexpectedly.
    while (std::getchar() != EOF) {}
    return std::ferror(stdin) ? 1 : 0;
}
