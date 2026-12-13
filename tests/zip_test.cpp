// Проверка встроенного zip-писателя: код берётся прямо из launcher.cpp (между маркерами ZIP_BEGIN / ZIP_END)
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>
namespace fs = std::filesystem;
#include "zipbody.inc"
int main(int argc, char** argv) {
    FileList f = {{"pack.mcmeta", "{\"pack\":1}\n"}, {"data/a/b.mcfunction", "particle flame ~ ~ ~\nпривет\n"}};
    return writeZip(argc > 1 ? argv[1] : "test.zip", f) ? 0 : 1;
}
