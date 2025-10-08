#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <filesystem>
#include "cli/cli.h"

int main(int argc, char* argv[]) {

    cli myCli(argc, argv);
    myCli.runCli();

    return 0;
}
