// The converted movies' list (ps2/movie.h Library): movies.txt, written by the converter beside the files it made.
//
//   openoutbreak-movies 1
//   # disc sector, sectors, pictures, rate (two numbers), width, height, file
//   1164352 22370 6142 30000 1001 512 368 1164352_PS2opening.ivf
//
// A line that can't be read fails the whole list: half a list would play some movies converted and leave no clue why others
// are not
#include "ps2/movie.h"

#include <fstream>
#include <sstream>

namespace Ps2::Movie
{
bool Library::Open(const std::string& folder, std::string& why)
{
    const std::string path = folder + "/movies.txt";
    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        why = "no list at " + path;
        return false;
    }
    std::stringstream text;
    text << file.rdbuf();
    return Parse(text.str(), folder, why);
}

bool Library::Parse(const std::string& text, const std::string& folder, std::string& why)
{
    m_movies.clear();
    std::istringstream lines(text);
    std::string line;
    // The first line says whose list this is, and which version of it
    if (!std::getline(lines, line) || line != ListHeader)
    {
        why = "the list does not start with \"" + std::string(ListHeader) + "\"";
        return false;
    }
    std::vector<Info> movies;
    for (int number = 2; std::getline(lines, line); number++)
    {
        // Empty lines and the converter's comment lines carry nothing
        if (line.empty() || line[0] == '#')
        {
            continue;
        }
        Info movie;
        std::string name;
        std::istringstream fields(line);
        fields >> movie.lsn >> movie.sectors >> movie.frames >> movie.fpsNum >> movie.fpsDen >> movie.width >> movie.height >> name;
        // Every number must be there and make sense: a picture rate of 0 would divide by zero in the schedule, and a name
        // with a folder in it could point outside the movies' folder
        const bool whole = !fields.fail() && !name.empty();
        const bool sane = movie.sectors != 0 && movie.frames != 0 && movie.fpsNum != 0 && movie.fpsDen != 0 &&
                          movie.width != 0 && movie.height != 0;
        const bool plainName = name.find('/') == std::string::npos && name.find('\\') == std::string::npos;
        if (!whole || !sane || !plainName)
        {
            why = "line " + std::to_string(number) + " of the list can't be used: " + line;
            return false;
        }
        movie.path = folder + "/" + name;
        movies.push_back(movie);
    }
    m_movies = std::move(movies);
    return true;
}

const Info* Library::Find(uint32_t lsn, uint32_t sectors, std::string& why) const
{
    for (const Info& movie : m_movies)
    {
        if (movie.lsn != lsn)
        {
            continue;
        }
        // The same sector on another disc (another release) is another file: its length tells them apart
        if (movie.sectors != sectors)
        {
            why = "the list's movie at sector " + std::to_string(lsn) + " is " + std::to_string(movie.sectors) +
                  " sectors long and the disc's is " + std::to_string(sectors) + ": converted from another disc";
            return nullptr;
        }
        // The list can outlive a file the player deleted
        std::FILE* file = std::fopen(movie.path.c_str(), "rb");
        if (file == nullptr)
        {
            why = movie.path + " is in the list but can't be opened";
            return nullptr;
        }
        std::fclose(file);
        return &movie;
    }
    why = "no converted movie for the disc file at sector " + std::to_string(lsn);
    return nullptr;
}
}
