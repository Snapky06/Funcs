#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <nlohmann/json.hpp>

namespace nl = nlohmann;

const int PAGE_SIZE = 512;
const int HEADER_SIZE = 8;
const int DATA_SIZE = PAGE_SIZE - HEADER_SIZE;
const int CACHE_SIZE = 8;

struct PageHeader
{
    uint32_t crc;
    uint16_t numRecords;
    uint16_t freeSpace;
};

static_assert(sizeof(PageHeader) == HEADER_SIZE, "PageHeader must be 8 bytes");

struct Student
{
    char account[10];
    std::string name;
    char telephone[12];
    int age;
    char date[8];
};

struct IndexEntry
{
    char account[10];
    long offset;
    int size;
};

struct CachePage
{
    long pageID;
    long fileOffset;
    char data[PAGE_SIZE];
    uint64_t timestamp;
};

inline void copyText(char* destiny, int size, std::string value)
{
    if (value.size() != size)
    {
        throw std::runtime_error("Invalid fixed text size");
    }

    std::memcpy(destiny, value.c_str(), size);
}

inline void from_json(const nl::json& j, Student& s)
{
    copyText(s.account, sizeof(s.account), j.at("account").get<std::string>());
    copyText(s.telephone, sizeof(s.telephone), j.at("telephone").get<std::string>());
    copyText(s.date, sizeof(s.date), j.at("date").get<std::string>());
    s.name = j.at("name").get<std::string>();
    s.age = j.at("age").get<int>();
}
