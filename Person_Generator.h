/* This file handles patient and doctor generation */
#include <array>
#include <string>
#include <random>
#include <string_view>

#include "Hospital_Types.h"

// Works by randomly choosing a first and last name, then randomly 
// generating a valid value for each other attribute.

// Name lists
inline constexpr std::array<std::string_view, 12> firstNames = {"Malik", "Katie", "Addyson", "Brayden", 
"Collin", "Joselyn", "Myah", "Dwayne", "Cristina", "Karma", "Gabriel", "Ann"};
inline constexpr std::array<std::string_view, 12> lastNames = {"Cowan", "Parker", "Roman", "Booker", 
"Chang", "Watts", "Buck", "Holloway", "Rios", "Duarte", "Montes", "Lester"};

namespace {
	// MT19937 setup
	inline std::random_device rd;
	inline std::mt19937 mt(rd());
}

// Helper function for random integer generation
int random_int(int min, int max) {
    std::uniform_int_distribution<int> dist(min, max);
    return dist(mt);
}

Patient generatePatient() {
    Patient newPatient;
	newPatient.name.append(firstNames[random_int(0, static_cast<int>(firstNames.size()) - 1)]);
	newPatient.name.append(" ");
	newPatient.name.append(lastNames[random_int(0, static_cast<int>(lastNames.size()) - 1)]);
	
	int year = random_int(1926, 2026); // generate birthdate in three parts
	int month = random_int(1, 12);
	int day = random_int(1, 28);  // Cheating because per month ranges would take a little longer to program
	newPatient.dob = std::to_string(year) + "-" + std::to_string(month) + "-" + std::to_string(day); // format "YYYY-MM-DD"
	
	newPatient.age = 2026 - year; // We aren't tracking current day in simulation, so age is based off 11/22/26
	if(month < 11) {
		if(day < 22)
			newPatient.age++; // Reduce age by one if 2026 birthday hasn't been reached.
	}
	
    newPatient.conditionLevel = random_int(2, 8);    // 0 -> 10, healthy -> critical
	newPatient.timeLimitToCritical = 10 - newPatient.conditionLevel; 
	
	return newPatient;
}

// Function that creates a new Doctor with random attributes.
Doctor generateDoctor() {
    Doctor newDoctor;
	newDoctor.name.append(firstNames[random_int(0, static_cast<int>(firstNames.size()) - 1)]);
	newDoctor.name.append(" ");
	newDoctor.name.append(lastNames[random_int(0, static_cast<int>(lastNames.size()) - 1)]);
	
	int year = random_int(1956, 1996); // generate birthdate in three parts, 30 - 70 y/o for doctors
	int month = random_int(1, 12);
	int day = random_int(1, 28);  // Cheating because per month ranges would take a little longer to program
	newDoctor.dob = std::to_string(year) + "-" + std::to_string(month) + "-" + std::to_string(day); // format "YYYY-MM-DD"
	
	newDoctor.age = 2026 - year; // We aren't tracking current day in simulation, so age is based off 11/22/26
	if(month < 11) {
		if(day < 22)
			newDoctor.age++; // Reduce age by one if 2026 birthday hasn't been reached.
	}
	
    newDoctor.skillLevel = random_int(1, 3);        // skill level that corresponds to treatment speed
    newDoctor.shiftStart = random_int(0, 24);     // when doctor starts and stops. run as 0 -> 24
    newDoctor.shiftEnd = (newDoctor.shiftStart + 12) % 12;	   // assuming a 12 hour shift for all doctors
	
	return newDoctor;
}