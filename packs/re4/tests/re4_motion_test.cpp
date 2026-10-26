// The RE4 pack's motion player (packs/re4/re4_motion.h) against tools/guest/re4_motion.py, which was checked by eye (walks,
// idles and staggers as in RE4): re4_motion_test DIR, DIR from tools/guest/re4_motion_fixture.py (your disc's motions).
#include "../re4_motion.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace fs = std::filesystem;

int main(int argc, char** argv)
{
    if (argc != 2)
    {
        std::printf("re4_motion_test DIR (DIR from tools/guest/re4_motion_fixture.py)\n");
        return 2;
    }
    fs::path dir = argv[1];
    std::vector<re4::Bone> bones;
    {
        std::ifstream in(dir / "bones.txt");
        re4::Bone b;
        while (in >> b.parent >> b.rest[0] >> b.rest[1] >> b.rest[2])
            bones.push_back(b);
    }
    if (bones.empty())
    {
        std::printf("%s: no bones.txt\n", dir.c_str());
        return 2;
    }
    int motions = 0, failures = 0;
    for (const auto& entry : fs::directory_iterator(dir))
    {
        if (entry.path().extension() != ".fcv")
            continue;
        std::ifstream f(entry.path(), std::ios::binary);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)), {});
        re4::Motion motion;
        std::string error;
        if (!motion.Parse(bytes, error))
        {
            std::printf("%s: %s\n", entry.path().filename().c_str(), error.c_str());
            failures++;
            continue;
        }
        motions++;
        std::ifstream expected(fs::path(entry.path()).replace_extension(".pose"));
        std::string line;
        while (std::getline(expected, line))
        {
            std::istringstream values(line);
            float frame;
            values >> frame;
            std::vector<re4::Mat4> world;
            re4::Pose(bones, motion, frame, world);
            float worst = 0;
            for (const re4::Mat4& m : world)
                for (int r = 0; r < 4; r++)
                    for (int c = 0; c < 4; c++)
                    {
                        float want;
                        values >> want;
                        // places in millimetres, turns as matrix entries: 0.05 mm, or 1e-4 of a unit
                        float tolerance = c == 3 ? 0.05f : 1e-4f;
                        worst = std::fmax(worst, std::fabs(m[r][c] - want) / tolerance);
                    }
            if (worst > 1)
            {
                std::printf("%s frame %g: %.1f times the tolerance off\n", entry.path().filename().c_str(), frame, worst);
                failures++;
            }
        }
    }
    std::printf("%d motions, %d failures\n", motions, failures);
    return failures || !motions ? 1 : 0;
}
