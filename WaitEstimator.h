#ifndef WAIT_ESTIMATOR_H
#define WAIT_ESTIMATOR_H

// Estimates how long queued patients will wait, based on doctor skill and shifts.
//
// Model (mirrors HospitalSimulation::step()):
//  - A treated patient's condition drops by 2 * skill each hour, so treatment
//    takes ceil(condition / (2 * skill)) hours.
//  - A waiting patient's condition rises by 1 each hour (and jumps to 10 once
//    their time-to-critical runs out), so the longer they wait, the longer
//    their treatment will take.
//  - Each hour, free on-shift doctors take patients from the front of the
//    priority queue in roster order.
// The estimate is a snapshot: new arrivals with higher priority can still cut in line.

#include <algorithm>
#include <climits>
#include <string>
#include <vector>

#include "Hospital_Types.h"

struct WaitEstimate {
    std::string patientName;
    int patientAge = 0;
    std::string patientDob;

    int waitHours = -1;   // hours until treatment starts; -1 = no doctor available in the next 48h
    int treatHours = 0;   // projected treatment length once started

    std::string doctorName;  // doctor projected to treat this patient
    std::string doctorDob;
    int doctorSkill = 0;
};

namespace WaitTime {

inline bool onShift(const Doctor& d, int hour) {
    hour = ((hour % 24) + 24) % 24;
    if (d.shiftStart <= d.shiftEnd) {
        return hour >= d.shiftStart && hour < d.shiftEnd;
    }
    return hour >= d.shiftStart || hour < d.shiftEnd;
}

// Hours needed to bring `condition` to 0 with a doctor of the given skill.
inline int treatmentHours(int condition, int skill) {
    int perHour = 2 * std::max(1, skill);
    return std::max(1, (condition + perHour - 1) / perHour);
}

inline const Patient* findPatient(const std::vector<Patient>& patients,
                                  const std::string& name, int age, const std::string& dob) {
    for (const Patient& p : patients) {
        if (p.name == name && p.age == age && p.dob == dob) return &p;
    }
    return nullptr;
}

inline const Doctor* findDoctor(const std::vector<Doctor>& doctors,
                                const std::string& name, const std::string& dob) {
    for (const Doctor& d : doctors) {
        if (d.name == name && d.dob == dob) return &d;
    }
    return nullptr;
}

// First step offset >= fromStep at which the doctor is on shift.
// Step offset 0 is the next simulation step, which runs at `nextHour`.
inline int firstOnShiftStep(const Doctor& d, int nextHour, int fromStep) {
    for (int s = std::max(0, fromStep); s < fromStep + 48; s++) {
        if (onShift(d, nextHour + s)) return s;
    }
    return -1;
}

// Hours left for a patient currently being treated.
inline int remainingTreatment(const Patient& p, const std::vector<Doctor>& doctors) {
    const Doctor* d = findDoctor(doctors, p.assignedDoctorName, p.assignedDoctorDob);
    return treatmentHours(p.conditionLevel, d ? d->skillLevel : 1);
}

// waitingInOrder must be in queue priority order (front of the queue first).
inline std::vector<WaitEstimate> estimateQueue(int nextHour,
                                               const std::vector<Doctor>& doctors,
                                               const std::vector<Patient>& active,
                                               const std::vector<Patient>& waitingInOrder) {
    // freeAt[i] = first step offset at which doctor i can take a new patient
    std::vector<int> freeAt(doctors.size(), 0);
    for (size_t i = 0; i < doctors.size(); i++) {
        const Doctor& d = doctors[i];
        if (!d.isBusy) continue;
        const Patient* p = findPatient(active, d.currentPatientName, d.currentPatientAge,
                                       d.currentPatientDob);
        if (p) {
            // Discharged during step (remaining - 1), and the doctor is reassigned in that same step
            freeAt[i] = treatmentHours(p->conditionLevel, d.skillLevel) - 1;
        }
    }

    std::vector<WaitEstimate> out;
    out.reserve(waitingInOrder.size());

    for (const Patient& p : waitingInOrder) {
        WaitEstimate e;
        e.patientName = p.name;
        e.patientAge = p.age;
        e.patientDob = p.dob;

        int best = -1;
        int bestStart = INT_MAX;
        for (size_t i = 0; i < doctors.size(); i++) {
            int s = firstOnShiftStep(doctors[i], nextHour, freeAt[i]);
            if (s >= 0 && s < bestStart) {  // strict < keeps roster order on ties, like the simulation
                best = static_cast<int>(i);
                bestStart = s;
            }
        }

        if (best >= 0) {
            const Doctor& d = doctors[best];
            int hoursWaited = bestStart + 1;  // condition worsens every step up to and including assignment
            int projectedCondition = std::min(10, p.conditionLevel + hoursWaited);
            if (p.timeLimitToCritical - hoursWaited <= 0) projectedCondition = 10;

            e.waitHours = hoursWaited;
            e.treatHours = treatmentHours(projectedCondition, d.skillLevel);
            e.doctorName = d.name;
            e.doctorDob = d.dob;
            e.doctorSkill = d.skillLevel;
            freeAt[best] = bestStart + e.treatHours;
        }

        out.push_back(e);
    }

    return out;
}

}  // namespace WaitTime

#endif
