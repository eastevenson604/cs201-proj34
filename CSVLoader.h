#ifndef CSVLOADER_H
#define CSVLOADER_H

#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "BTree.h"
#include "Hospital_Types.h"

class CSVLoader {
private:
    static std::string trim(const std::string& s) {
        size_t start = s.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) return "";
        size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(start, end - start + 1);
    }

    static std::vector<std::string> splitLine(const std::string& line) {
        std::vector<std::string> tokens;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, ',')) {
            tokens.push_back(trim(item));
        }
        return tokens;
    }

public:
    // Loads doctors directly into the Doctor B-Tree (and optionally an active roster vector)
    static bool loadDoctors(const std::string& filename,
                            BTree<Doctor>& doctorTree,
                            std::vector<Doctor>* rosterOut = nullptr) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Could not open " << filename << "\n";
            return false;
        }

        std::string line;
        bool isHeader = true;
        int lineNum = 0;

        while (std::getline(file, line)) {
            lineNum++;
            if (trim(line).empty()) continue;

            if (isHeader) {
                isHeader = false;
                continue;
            }

            std::vector<std::string> cols = splitLine(line);
            if (cols.size() < 6) {
                std::cerr << "Warning: Skipping malformed doctor row at line " << lineNum << "\n";
                continue;
            }

            try {
                Doctor d;
                d.name = cols[0];
                d.age = std::stoi(cols[1]);
                d.dob = cols[2];
                d.skillLevel = std::stoi(cols[3]);
                d.shiftStart = std::stoi(cols[4]);
                d.shiftEnd = std::stoi(cols[5]);
                d.isBusy = false;

                doctorTree.insert(d);
                if (rosterOut != nullptr) {
                    rosterOut->push_back(d);
                }
            } catch (const std::exception& e) {
                std::cerr << "Warning: Parse error in " << filename << " at line " << lineNum
                          << " (" << e.what() << ")\n";
            }
        }

        return true;
    }

    // Loads scheduled patients from CSV so the simulation can admit them at their arrivalTime
    static bool loadPatients(const std::string& filename, std::vector<Patient>& scheduledPatients) {
        std::ifstream file(filename);
        if (!file.is_open()) {
            std::cerr << "Error: Could not open " << filename << "\n";
            return false;
        }

        std::string line;
        bool isHeader = true;
        int lineNum = 0;

        while (std::getline(file, line)) {
            lineNum++;
            if (trim(line).empty()) continue;

            if (isHeader) {
                isHeader = false;
                continue;
            }

            std::vector<std::string> cols = splitLine(line);
            if (cols.size() < 6) {
                std::cerr << "Warning: Skipping malformed patient row at line " << lineNum << "\n";
                continue;
            }

            try {
                Patient p;
                p.name = cols[0];
                p.age = std::stoi(cols[1]);
                p.dob = cols[2];
                p.conditionLevel = std::stoi(cols[3]);
                p.arrivalTime = std::stoi(cols[4]);
                p.timeLimitToCritical = std::stoi(cols[5]);

                scheduledPatients.push_back(p);
            } catch (const std::exception& e) {
                std::cerr << "Warning: Parse error in " << filename << " at line " << lineNum
                          << " (" << e.what() << ")\n";
            }
        }

        return true;
    }
};

#endif