#include "CliArgs.hpp"
#include <iostream>

CliArgs::CliArgs(int argc, char* argv[])
{
    valid = true;
    parse(argc, argv);
}

std::string CliArgs::withExtension(std::string name, std::string extension)
{
    size_t slash = name.find_last_of("/\\");
    size_t dot = name.find_last_of('.');

    if (dot != std::string::npos && (slash == std::string::npos || dot > slash))
    {
        name = name.substr(0, dot);
    }

    return name + extension;
}

void CliArgs::printUsage()
{
    std::cout << "Usage:\n";
    std::cout << program << " --file data [--index index] add --student students\n";
    std::cout << program << " --file data [--index index] search account\n";
    std::cout << program << " --file data [--index index] delete account\n";
    std::cout << program << " --file data [--index index] update --student students\n";
}

void CliArgs::parse(int argc, char* argv[])
{
    program = argv[0];

    for (int i = 1; i < argc; i++)
    {
        std::string arg = argv[i];

        if (arg == "--file" && i + 1 < argc) dataPath = argv[++i];
        else if (arg == "--index" && i + 1 < argc) indexPath = argv[++i];
        else if (arg == "--student" && i + 1 < argc) studentPath = argv[++i];
        else if (arg == "add" || arg == "search" || arg == "delete" || arg == "update")
        {
            if (!command.empty())
            {
                valid = false;
                error = "Use only one command";
                return;
            }

            command = arg;

            if ((command == "search" || command == "delete") && i + 1 < argc)
            {
                account = argv[++i];
            }
        }
        else
        {
            valid = false;
            error = "Invalid argument: " + arg;
            return;
        }
    }

    if (dataPath.empty())
    {
        valid = false;
        error = "--file is required";
        return;
    }

    if (command.empty())
    {
        valid = false;
        error = "Command is required";
        return;
    }

    if ((command == "search" || command == "delete") && account.empty())
    {
        valid = false;
        error = "Account is required";
        return;
    }

    if ((command == "add" || command == "update") && studentPath.empty())
    {
        valid = false;
        error = "--student is required";
        return;
    }

    if (indexPath.empty()) indexPath = dataPath;

    dataPath = withExtension(dataPath, ".dat");
    indexPath = withExtension(indexPath, ".idx");
    if (!studentPath.empty()) studentPath = withExtension(studentPath, ".json");
}
