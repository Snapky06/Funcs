#pragma once

#include "Records.hpp"
#include <fstream>
#include <string>
#include <vector>

class StudentManager
{
public:
    StudentManager(std::string dataPath, std::string indexPath);

    bool open();
    bool add(std::string jsonPath);
    bool update(std::string jsonPath);
    bool search(std::string account, Student& student);
    bool deleteStudent(std::string account);

private:
    std::string dataPath_;
    std::string indexPath_;
    std::vector<IndexEntry> indexes_;
    std::vector<CachePage> cache_;
    uint64_t clock_;

    bool readStudents(std::string jsonPath, std::vector<Student>& students);
    std::string serializeStudent(Student student);
    Student deserializeStudent(std::string record);

    bool addStudent(Student student);
    bool updateStudent(Student student);

    bool loadIndex();
    bool saveIndex();
    int findIndexPosition(std::string account);
    bool insertIndex(IndexEntry entry);
    void moveOffsetsAfter(long offset, int bytes);

    bool openDataFile(std::fstream& file);

    int findCache(long id);
    bool getPage(std::fstream& file, long id, char page[PAGE_SIZE]);
    bool savePage(std::fstream& file, long id, char page[PAGE_SIZE]);
    long findPageWithSpace(std::fstream& file, int recordSize);

    bool readRecord(IndexEntry entry, std::string& record);
    bool deleteFromPage(char page[PAGE_SIZE], int local, int recordSize);
};
