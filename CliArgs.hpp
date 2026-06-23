#pragma once

#include <string>

class CliArgs
{
public:
    std::string dataPath;
    std::string indexPath;
    std::string studentPath;
    std::string command;
    std::string account;
    std::string error;
    bool valid;

    CliArgs(int argc, char* argv[]);
    void printUsage();

private:
    std::string program;

    void parse(int argc, char* argv[]);
    std::string withExtension(std::string name, std::string extension);
};
