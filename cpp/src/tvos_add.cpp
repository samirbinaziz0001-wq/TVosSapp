#include "config.hpp"

#include <iostream>
#include <string>

static void printUsage() {
    std::cout << "TVosSapp Home Bar App Manager (tvos-add)\n"
              << "Usage:\n"
              << "  tvos-add \"App Name\" \"command\" [BADGE]\n"
              << "  tvos-add --remove \"App Name\"\n"
              << "  tvos-add --list\n";
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage();
        return 1;
    }

    std::string arg1 = argv[1];
    if (arg1 == "-h" || arg1 == "--help") {
        printUsage();
        return 0;
    }

    if (arg1 == "--list" || arg1 == "-l") {
        auto apps = tvos::config::loadCustomApps();
        if (apps.empty()) {
            std::cout << "No custom terminal apps added yet.\n";
            return 0;
        }
        for (const auto& a : apps) {
            std::cout << "  [" << (a.badge.empty() ? "TERM" : a.badge) << "] "
                      << a.name << " -> " << a.command << " (id: " << a.id << ")\n";
        }
        return 0;
    }

    if (arg1 == "--remove" || arg1 == "-r") {
        if (argc < 3) {
            std::cerr << "Error: Specify app name or id to remove.\n";
            return 1;
        }
        if (tvos::config::removeCustomApp(argv[2])) {
            std::cout << "Removed '" << argv[2] << "' from TVosSapp Home Bar.\n";
            return 0;
        } else {
            std::cerr << "No app matching '" << argv[2] << "' found.\n";
            return 1;
        }
    }

    if (argc < 3) {
        printUsage();
        return 1;
    }

    std::string name = argv[1];
    std::string cmd = argv[2];
    std::string badge = (argc >= 4) ? argv[3] : "TERM";

    if (tvos::config::addCustomApp(name, cmd, badge)) {
        std::cout << "Added '" << name << "' (" << cmd << ") to TVosSapp Home Apps Bar.\n";
        return 0;
    }

    std::cerr << "Failed to write custom app database.\n";
    return 1;
}
