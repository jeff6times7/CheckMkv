#include <matroskafile.h>
#include <tfilestream.h>
#include <iostream>

int main(int argc, char **argv) {
    int result = 0;
    for (int i = 1; i < argc; ++i) {
        TagLib::FileStream stream(argv[i], true);
        TagLib::Matroska::File mkv(&stream);
        bool valid = mkv.isValid();

        std::cout << (valid ? "VALID   " : "INVALID ")
                  << argv[i] << '\n';

        if (!valid) result = 1;
    }
    return result;
}
