#include "StudentManager.hpp"
#include <cstring>
#include <sstream>
#include <zlib.h>

long pageStart(long id)
{
    return id * PAGE_SIZE;
}

PageHeader getHeader(char page[PAGE_SIZE])
{
    PageHeader header;
    std::memcpy(&header, page, sizeof(header));
    return header;
}

void setHeader(char page[PAGE_SIZE], PageHeader header)
{
    std::memcpy(page, &header, sizeof(header));
}

void updateCRC(char page[PAGE_SIZE])
{
    PageHeader header = getHeader(page);
    header.crc = crc32(0L, reinterpret_cast<const Bytef*>(page + 4), PAGE_SIZE - 4);
    setHeader(page, header);
}

bool validCRC(char page[PAGE_SIZE])
{
    PageHeader header = getHeader(page);
    return header.crc == crc32(0L, reinterpret_cast<const Bytef*>(page + 4), PAGE_SIZE - 4);
}

void createPage(char page[PAGE_SIZE])
{
    std::memset(page, 0, PAGE_SIZE);

    PageHeader header = {};
    header.freeSpace = DATA_SIZE;

    setHeader(page, header);
    updateCRC(page);
}

StudentManager::StudentManager(std::string dataPath, std::string indexPath)
{
    dataPath_ = dataPath;
    indexPath_ = indexPath;
    clock_ = 0;
}

bool StudentManager::open()
{
    return loadIndex();
}

bool StudentManager::add(std::string jsonPath)
{
    std::vector<Student> students;
    if (!readStudents(jsonPath, students)) return false;

    for (int i = 0; i < static_cast<int>(students.size()); i++)
    {
        if (!addStudent(students[i])) return false;
    }

    return true;
}

bool StudentManager::update(std::string jsonPath)
{
    std::vector<Student> students;
    if (!readStudents(jsonPath, students)) return false;

    for (int i = 0; i < static_cast<int>(students.size()); i++)
    {
        if (!updateStudent(students[i])) return false;
    }

    return true;
}

bool StudentManager::search(std::string account, Student& student)
{
    int pos = findIndexPosition(account);
    if (pos == -1) return false;

    std::string record;
    if (!readRecord(indexes_[pos], record)) return false;

    student = deserializeStudent(record);
    return true;
}

bool StudentManager::deleteStudent(std::string account)
{
    int pos = findIndexPosition(account);
    if (pos == -1) return false;

    IndexEntry entry = indexes_[pos];

    std::fstream file;
    if (!openDataFile(file)) return false;

    char page[PAGE_SIZE];
    long id = entry.offset / PAGE_SIZE;
    int local = static_cast<int>(entry.offset % PAGE_SIZE);

    if (!getPage(file, id, page)) return false;
    if (!deleteFromPage(page, local, entry.size)) return false;

    indexes_.erase(indexes_.begin() + pos);
    moveOffsetsAfter(entry.offset, entry.size);

    return savePage(file, id, page) && saveIndex();
}

bool StudentManager::readStudents(std::string jsonPath, std::vector<Student>& students)
{
    std::ifstream file(jsonPath);
    if (!file.is_open()) return false;

    nl::json json;
    file >> json;

    if (json.is_array())
    {
        for (int i = 0; i < static_cast<int>(json.size()); i++)
        {
            students.push_back(json[i].get<Student>());
        }
    }
    else
    {
        students.push_back(json.get<Student>());
    }

    return true;
}

std::string StudentManager::serializeStudent(Student student)
{
    int nameSize = static_cast<int>(student.name.size());

    std::string record;
    record.append(student.account, sizeof(student.account));
    record.append(reinterpret_cast<char*>(&nameSize), sizeof(nameSize));
    record.append(student.name.c_str(), nameSize);
    record.append(student.telephone, sizeof(student.telephone));
    record.append(reinterpret_cast<char*>(&student.age), sizeof(student.age));
    record.append(student.date, sizeof(student.date));

    return record;
}

Student StudentManager::deserializeStudent(std::string record)
{
    std::stringstream f(record);

    Student s;
    int nameSize = 0;

    f.read(s.account, sizeof(s.account));
    f.read(reinterpret_cast<char*>(&nameSize), sizeof(nameSize));

    s.name.resize(nameSize);

    f.read(&s.name[0], nameSize);
    f.read(s.telephone, sizeof(s.telephone));
    f.read(reinterpret_cast<char*>(&s.age), sizeof(s.age));
    f.read(s.date, sizeof(s.date));

    return s;
}

bool StudentManager::addStudent(Student student)
{
    std::string account(student.account, sizeof(student.account));
    if (findIndexPosition(account) != -1) return false;

    std::string record = serializeStudent(student);
    if (record.size() > DATA_SIZE) return false;

    std::fstream file;
    if (!openDataFile(file)) return false;

    long id = findPageWithSpace(file, static_cast<int>(record.size()));

    char page[PAGE_SIZE];
    if (id == -1)
    {
        file.clear();
        file.seekp(0, std::ios::end);
        id = static_cast<long>(file.tellp()) / PAGE_SIZE;
        createPage(page);
    }
    else
    {
        if (!getPage(file, id, page)) return false;
    }

    PageHeader header = getHeader(page);
    int local = HEADER_SIZE + (DATA_SIZE - header.freeSpace);
    std::memcpy(page + local, record.data(), record.size());

    header.numRecords++;
    header.freeSpace -= static_cast<uint16_t>(record.size());
    setHeader(page, header);

    IndexEntry entry;
    std::memcpy(entry.account, student.account, sizeof(student.account));
    entry.offset = pageStart(id) + local;
    entry.size = static_cast<int>(record.size());

    if (!insertIndex(entry)) return false;
    return savePage(file, id, page) && saveIndex();
}

bool StudentManager::updateStudent(Student student)
{
    std::string account(student.account, sizeof(student.account));
    int pos = findIndexPosition(account);
    if (pos == -1) return false;

    std::string record = serializeStudent(student);
    if (record.size() > DATA_SIZE) return false;

    if (record.size() > static_cast<size_t>(indexes_[pos].size))
    {
        return deleteStudent(account) && addStudent(student);
    }

    IndexEntry& entry = indexes_[pos];

    std::fstream file;
    if (!openDataFile(file)) return false;

    char page[PAGE_SIZE];
    long id = entry.offset / PAGE_SIZE;
    int local = static_cast<int>(entry.offset % PAGE_SIZE);
    int oldSize = entry.size;
    int newSize = static_cast<int>(record.size());

    if (!getPage(file, id, page)) return false;

    PageHeader header = getHeader(page);
    int end = HEADER_SIZE + (DATA_SIZE - header.freeSpace);

    std::memcpy(page + local, record.data(), newSize);

    if (newSize < oldSize)
    {
        int diff = oldSize - newSize;
        std::memmove(page + local + newSize, page + local + oldSize, end - local - oldSize);
        std::memset(page + end - diff, 0, diff);
        header.freeSpace += static_cast<uint16_t>(diff);
        setHeader(page, header);
        moveOffsetsAfter(entry.offset, diff);
    }

    entry.size = newSize;
    return savePage(file, id, page) && saveIndex();
}

bool StudentManager::loadIndex()
{
    indexes_.clear();

    std::ifstream file(indexPath_, std::ios::binary);

    if (!file.is_open())
    {
        std::ofstream create(indexPath_, std::ios::binary);
        return create.is_open();
    }

    IndexEntry entry;
    while (file.read(reinterpret_cast<char*>(&entry), sizeof(entry)))
    {
        indexes_.push_back(entry);
    }

    return true;
}

bool StudentManager::saveIndex()
{
    std::ofstream file(indexPath_, std::ios::binary | std::ios::trunc);
    if (!file.is_open()) return false;

    for (int i = 0; i < static_cast<int>(indexes_.size()); i++)
    {
        file.write(reinterpret_cast<char*>(&indexes_[i]), sizeof(IndexEntry));
    }

    return true;
}

int StudentManager::findIndexPosition(std::string account)
{
    if (account.size() != 10) return -1;

    int left = 0;
    int right = static_cast<int>(indexes_.size()) - 1;

    while (left <= right)
    {
        int mid = left + (right - left) / 2;
        int cmp = std::memcmp(indexes_[mid].account, account.c_str(), 10);

        if (cmp == 0) return mid;
        if (cmp < 0) left = mid + 1;
        else right = mid - 1;
    }

    return -1;
}

bool StudentManager::insertIndex(IndexEntry entry)
{
    for (int i = 0; i < static_cast<int>(indexes_.size()); i++)
    {
        int cmp = std::memcmp(indexes_[i].account, entry.account, 10);

        if (cmp == 0) return false;

        if (cmp > 0)
        {
            indexes_.insert(indexes_.begin() + i, entry);
            return true;
        }
    }

    indexes_.push_back(entry);
    return true;
}

void StudentManager::moveOffsetsAfter(long offset, int bytes)
{
    long start = (offset / PAGE_SIZE) * PAGE_SIZE;
    long end = start + PAGE_SIZE;

    for (int i = 0; i < static_cast<int>(indexes_.size()); i++)
    {
        if (indexes_[i].offset > offset && indexes_[i].offset < end)
        {
            indexes_[i].offset -= bytes;
        }
    }
}

bool StudentManager::openDataFile(std::fstream& file)
{
    file.open(dataPath_, std::ios::binary | std::ios::in | std::ios::out);
    if (file.is_open()) return true;

    std::ofstream create(dataPath_, std::ios::binary);
    create.close();

    file.open(dataPath_, std::ios::binary | std::ios::in | std::ios::out);
    return file.is_open();
}

int StudentManager::findCache(long id)
{
    for (int i = 0; i < static_cast<int>(cache_.size()); i++)
    {
        if (cache_[i].pageID == id) return i;
    }

    return -1;
}

bool StudentManager::getPage(std::fstream& file, long id, char page[PAGE_SIZE])
{
    int pos = findCache(id);

    if (pos != -1)
    {
        cache_[pos].timestamp = ++clock_;
        std::memcpy(page, cache_[pos].data, PAGE_SIZE);
        return true;
    }

    file.clear();
    file.seekg(pageStart(id), std::ios::beg);
    file.read(page, PAGE_SIZE);

    if (!file || !validCRC(page)) return false;

    CachePage cachePage;
    cachePage.pageID = id;
    cachePage.fileOffset = pageStart(id);
    cachePage.timestamp = ++clock_;
    std::memcpy(cachePage.data, page, PAGE_SIZE);

    if (cache_.size() < CACHE_SIZE)
    {
        cache_.push_back(cachePage);
    }
    else
    {
        int oldest = 0;

        for (int i = 1; i < static_cast<int>(cache_.size()); i++)
        {
            if (cache_[i].timestamp < cache_[oldest].timestamp) oldest = i;
        }

        cache_[oldest] = cachePage;
    }

    return true;
}

bool StudentManager::savePage(std::fstream& file, long id, char page[PAGE_SIZE])
{
    updateCRC(page);

    file.clear();
    file.seekp(pageStart(id), std::ios::beg);
    file.write(page, PAGE_SIZE);

    int pos = findCache(id);
    if (pos != -1) std::memcpy(cache_[pos].data, page, PAGE_SIZE);

    return file.good();
}

long StudentManager::findPageWithSpace(std::fstream& file, int recordSize)
{
    file.clear();
    file.seekg(0, std::ios::end);

    long pages = static_cast<long>(file.tellg()) / PAGE_SIZE;

    for (long id = 0; id < pages; id++)
    {
        char page[PAGE_SIZE];
        if (!getPage(file, id, page)) return -1;
        if (getHeader(page).freeSpace >= recordSize) return id;
    }

    return -1;
}

bool StudentManager::readRecord(IndexEntry entry, std::string& record)
{
    std::fstream file;
    if (!openDataFile(file)) return false;

    char page[PAGE_SIZE];
    long id = entry.offset / PAGE_SIZE;
    int local = static_cast<int>(entry.offset % PAGE_SIZE);

    if (!getPage(file, id, page)) return false;

    record.assign(page + local, entry.size);
    return true;
}

bool StudentManager::deleteFromPage(char page[PAGE_SIZE], int local, int recordSize)
{
    PageHeader header = getHeader(page);
    int end = HEADER_SIZE + (DATA_SIZE - header.freeSpace);

    std::memmove(page + local, page + local + recordSize, end - local - recordSize);
    std::memset(page + end - recordSize, 0, recordSize);

    header.numRecords--;
    header.freeSpace += static_cast<uint16_t>(recordSize);

    setHeader(page, header);
    return true;
}
