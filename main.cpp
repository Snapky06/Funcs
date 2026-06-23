#include "CliArgs.hpp"
#include "StudentManager.hpp"
#include <iostream>

void printStudent(Student s)
{
    std::cout << "Account: " << std::string(s.account, sizeof(s.account)) << "\n";
    std::cout << "Name: " << s.name << "\n";
    std::cout << "Telephone: " << std::string(s.telephone, sizeof(s.telephone)) << "\n";
    std::cout << "Age: " << s.age << "\n";
    std::cout << "Date: " << std::string(s.date, sizeof(s.date)) << "\n";
}

int main(int argc, char* argv[])
{
    CliArgs cli(argc, argv);

    if (!cli.valid)
    {
        std::cerr << cli.error << "\n";
        cli.printUsage();
        return 1;
    }

    StudentManager manager(cli.dataPath, cli.indexPath);

    if (!manager.open())
    {
        std::cerr << "Could not open the index file\n";
        return 1;
    }

    try
    {
        bool ok = false;

        if (cli.command == "add") ok = manager.add(cli.studentPath);
        else if (cli.command == "update") ok = manager.update(cli.studentPath);
        else if (cli.command == "delete") ok = manager.deleteStudent(cli.account);
        else if (cli.command == "search")
        {
            Student student;
            ok = manager.search(cli.account, student);
            if (ok) printStudent(student);
        }

        if (!ok)
        {
            std::cerr << "Command failed\n";
            return 1;
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    return 0;
}
