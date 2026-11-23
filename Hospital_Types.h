#ifndef HOSPITAL_TYPES_H
#define HOSPITAL_TYPES_H

#include <iostream>
#include <string>
#include <tuple>

struct Patient { //Patient data type
    std::string name;
    int age;
    std::string dob;       // format "YYYY-MM-DD"
    int conditionLevel;    // 0 -> 10, healthy -> critical
    int arrivalTime;     // time done as 0 -> 24
    int timeLimitToCritical; // will start as a scaled version of intial condition level, maybe 0 -> 30 hours and 10 -> 0 hours, formula (30 - 3*level)
    bool beingTreated = false;
    std::string assignedDoctorName;
    std::string assignedDoctorDob;

    // Composite key comparison for B-Tree ordering and lookup
    bool operator<(const Patient& other) const {
        return std::tie(name, age, dob) < std::tie(other.name, other.age, other.dob);
    }

    friend std::ostream& operator<<(std::ostream& os, const Patient& p) {
        os << p.name << " (Age: " << p.age << ", DOB: " << p.dob
           << ", Condition: " << p.conditionLevel << ")";
        return os;
    }
};

struct Doctor { //Doctor data type
    std::string name;
    int age;
    std::string dob;       // format "YYYY-MM-DD"
    int skillLevel;        //skill level for faster treatment time. 3 -> 1 hour, 2 -> 2 hours, 1 -> 3 hours? Doctors could reduce 
	                       // condition level by their skill level once per time step, and finish when shift ends or patient condition level is 0.
    int shiftStart;        //when doctor starts and stops. run as 0 -> 24
    int shiftEnd;		   // assuming a 12 hour shift for all doctors
    bool isBusy = false; 
    std::string currentPatientName;
    int currentPatientAge = 0;
    std::string currentPatientDob; 

    bool operator<(const Doctor& other) const {
        return std::tie(name, age, dob) < std::tie(other.name, other.age, other.dob);
    }

    friend std::ostream& operator<<(std::ostream& os, const Doctor& d) {
        os << "Dr. " << d.name << " (Skill: " << d.skillLevel
           << ", Shift: " << d.shiftStart << "-" << d.shiftEnd << ")";
        return os;
    }
};

#endif