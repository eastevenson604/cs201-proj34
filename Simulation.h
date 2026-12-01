#ifndef SIMULATION_H
#define SIMULATION_H

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <queue>
#include <string>
#include <unordered_map>
#include <vector>

#include "BTree.h"
#include "Hospital_Types.h"
#include "Person_Generator.h"

struct PatientPriorityCompare {
    // Returns true if 'a' has LOWER priority than 'b' (so 'b' pops first)
    bool operator()(const Patient& a, const Patient& b) const {
        if (a.conditionLevel != b.conditionLevel) {
            return a.conditionLevel < b.conditionLevel; // Higher condition (closer to 10) first
        }
        if (a.timeLimitToCritical != b.timeLimitToCritical) {
            return a.timeLimitToCritical > b.timeLimitToCritical; // Smaller time limit first
        }
        return a.arrivalTime > b.arrivalTime; // Earlier arrival first
    }
};

class HospitalSimulation {
private:
    BTree<Patient>& patientTree;
    BTree<Doctor>& doctorTree;
    std::vector<Doctor> doctorRoster;
    std::vector<Patient> scheduledPool;
    std::vector<Patient> activePatients; // Tracks currently admitted (non-discharged) patients
    std::vector<Patient> dischargedPatients;
    std::priority_queue<Patient, std::vector<Patient>, PatientPriorityCompare> waitQueue;
	std::unordered_map<int, std::optional<Patient>> rooms; // map of room numbers to patient occupants. 

    int currentHour = 0; // 0 -> 24

    bool isOnShift(const Doctor& d, int hour) const {
        if (d.shiftStart <= d.shiftEnd) {
            return hour >= d.shiftStart && hour < d.shiftEnd;
        }
        // Handles wrap-around shifts (e.g., 22 -> 6) if ever used
        return hour >= d.shiftStart || hour < d.shiftEnd;
    }

    int findPatientIndex(const std::string& name, int age, const std::string& dob) const {
        for (size_t i = 0; i < activePatients.size(); i++) {
            if (activePatients[i].name == name &&
                activePatients[i].age == age &&
                activePatients[i].dob == dob) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    int findDoctorIndex(const std::string& name, int age, const std::string& dob) const {
        for (size_t i = 0; i < doctorRoster.size(); i++) {
            if (doctorRoster[i].name == name &&
                doctorRoster[i].age == age &&
                doctorRoster[i].dob == dob) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // Rebuilds priority queue from current waiting patients so updated conditions/timers are accurate
    void rebuildWaitQueue() {
        while (!waitQueue.empty()) {
            waitQueue.pop();
        }
        for (const auto& p : activePatients) {
            if (!p.beingTreated && p.conditionLevel > 0) {
                waitQueue.push(p);
            }
        }
    }

    void syncPatientToBTree(const Patient& p) {
        if (Patient* existing = patientTree.search(p)) {
            *existing = p;
        } else {
            patientTree.insert(p);
        }
    }

    void syncDoctorToBTree(const Doctor& d) {
        if (Doctor* existing = doctorTree.search(d)) {
            *existing = d;
        } else {
            doctorTree.insert(d);
        }
    }

    void admitPatient(Patient p) {
        p.arrivalTime = currentHour;
        p.beingTreated = false;
        p.assignedDoctorDob.clear();
        p.conditionLevel = std::clamp(p.conditionLevel, 0, 10);

        activePatients.push_back(p);
        patientTree.insert(p);
        waitQueue.push(p);
        std::cout << "  [Arrive] " << p << "\n";
    }

    int randomArrivalCount() const {
        // 0: 20%, 1: 60%, 2: 20%
        int r = std::rand() % 100;
        if (r < 40) return 0;
        if (r < 90) return 1;
        return 2;
    }

public:
    HospitalSimulation(BTree<Patient>& pTree, // B-Tree that holds patients
                       BTree<Doctor>& dTree, // B-Tree that holds doctors
                       const std::vector<Doctor>& doctors, // list of doctors
                       const std::vector<Patient>& patients) // list of patients
        : patientTree(pTree),
          doctorTree(dTree),
          doctorRoster(doctors),
          scheduledPool(patients) 
		{ // Begin constructor body
			for (const auto& d : doctorRoster) {
            syncDoctorToBTree(d);
			}
			for(unsigned int i = 0; i < doctors.size(); i++) { // Create a key in the rooms map for each doctor.
			rooms[i+1] = std::nullopt; }  // Rooms are empty to start.  
		}
		

    int getHour() const { return currentHour; }
    size_t getWaitingCount() const { return waitQueue.size(); }
    size_t getActiveCount() const { return activePatients.size(); }
    size_t getDischargedCount() const { return dischargedPatients.size(); }

    // Read-only views used by the GUI
    const std::vector<Doctor>& getDoctors() const { return doctorRoster; }
    const std::vector<Patient>& getActivePatients() const { return activePatients; }
    const std::vector<Patient>& getDischargedPatients() const { return dischargedPatients; }
    const std::vector<Patient>& getScheduledPatients() const { return scheduledPool; }

    // Waiting patients in queue priority order (front of the queue first), with current data
    std::vector<Patient> getWaitingInOrder() const {
        std::vector<Patient> out;
        auto copy = waitQueue;
        while (!copy.empty()) {
            const Patient& top = copy.top();
            int idx = findPatientIndex(top.name, top.age, top.dob);
            if (idx != -1 && !activePatients[idx].beingTreated) {
                out.push_back(activePatients[idx]);
            }
            copy.pop();
        }
        return out;
    }

    bool removePatient(const std::string& name, int age, const std::string& dob) {
        Patient key{};
        key.name = name;
        key.age = age;
        key.dob = dob;
        bool removed = false;

        for (auto it = activePatients.begin(); it != activePatients.end(); ++it) {
            if (it->name != name || it->age != age || it->dob != dob) continue;

            if (it->beingTreated) {
                for (auto& doctor : doctorRoster) {
                    if (doctor.name == it->assignedDoctorName &&
                        doctor.dob == it->assignedDoctorDob &&
                        doctor.currentPatientName == name &&
                        doctor.currentPatientAge == age &&
                        doctor.currentPatientDob == dob) {
                        doctor.isBusy = false;
                        doctor.currentPatientName.clear();
                        doctor.currentPatientAge = 0;
                        doctor.currentPatientDob.clear();
                        syncDoctorToBTree(doctor);
                        break;
                    }
                }
            }
            activePatients.erase(it);
            removed = true;
            break;
        }

        const auto scheduledEnd = std::remove_if(
            scheduledPool.begin(), scheduledPool.end(),
            [&](const Patient& p) { return p.name == name && p.age == age && p.dob == dob; });
        if (scheduledEnd != scheduledPool.end()) {
            scheduledPool.erase(scheduledEnd, scheduledPool.end());
            removed = true;
        }

        const auto dischargedEnd = std::remove_if(
            dischargedPatients.begin(), dischargedPatients.end(),
            [&](const Patient& p) { return p.name == name && p.age == age && p.dob == dob; });
        if (dischargedEnd != dischargedPatients.end()) {
            dischargedPatients.erase(dischargedEnd, dischargedPatients.end());
            removed = true;
        }

        removed = patientTree.remove(key) || removed;
        rebuildWaitQueue();
        return removed;
    }

    bool removeDoctor(const std::string& name, int age, const std::string& dob) {
        Doctor key{};
        key.name = name;
        key.age = age;
        key.dob = dob;
        bool removed = false;

        for (auto it = doctorRoster.begin(); it != doctorRoster.end(); ++it) {
            if (it->name != name || it->age != age || it->dob != dob) continue;

            if (it->isBusy) {
                const int patientIndex = findPatientIndex(it->currentPatientName,
                                                          it->currentPatientAge,
                                                          it->currentPatientDob);
                if (patientIndex != -1) {
                    Patient& patient = activePatients[patientIndex];
                    patient.beingTreated = false;
                    patient.assignedDoctorName.clear();
                    patient.assignedDoctorDob.clear();
                    syncPatientToBTree(patient);
                }
            }
            doctorRoster.erase(it);
            removed = true;
            break;
        }

        removed = doctorTree.remove(key) || removed;
        rebuildWaitQueue();
        return removed;
    }

    void step() {
        std::cout << "\n=== Time Step: Hour " << currentHour << " ===\n";

        // 1. Update condition levels for all active patients
        for (auto& p : activePatients) {
            if (p.beingTreated) {
                int dIdx = findDoctorIndex("", 0, p.assignedDoctorDob);
                int skill = 1;
                for (size_t i = 0; i < doctorRoster.size(); i++) {
                    if (doctorRoster[i].dob == p.assignedDoctorDob &&
                        doctorRoster[i].name == p.assignedDoctorName) {
                        dIdx = static_cast<int>(i);
                        skill = std::max(1, doctorRoster[i].skillLevel);
                        break;
                    }
                }
                (void)dIdx;
                // Higher skill lowers condition faster toward 0
                p.conditionLevel = std::max(0, p.conditionLevel - skill * 2);
            } else {
                // Waiting in queue: condition worsens toward 10, time limit decreases
                p.conditionLevel = std::min(10, p.conditionLevel + 1);
                p.timeLimitToCritical = std::max(0, p.timeLimitToCritical - 1);
                if (p.timeLimitToCritical == 0) {
                    p.conditionLevel = 10;
                }
            }
            syncPatientToBTree(p);
        }

        // 2. Discharge patients with condition level 0 (without needing B-Tree delete)
        for (auto& doc : doctorRoster) { 
            if (doc.isBusy) {
                int pIdx = findPatientIndex(doc.currentPatientName,
                                            doc.currentPatientAge,
                                            doc.currentPatientDob);
                if (pIdx != -1 && activePatients[pIdx].conditionLevel == 0) { // Free doctors who are working on patients with condition level 0.
                    doc.isBusy = false;
                    doc.currentPatientName.clear();
                    doc.currentPatientAge = 0;
                    doc.currentPatientDob.clear();
                    syncDoctorToBTree(doc);
                }
            }
        }

        std::vector<Patient> stillActive;
        for (auto& p : activePatients) { // Discharge patients with condition level 0.
            if (p.conditionLevel == 0) {
                p.beingTreated = false;
                p.assignedDoctorName.clear();
                p.assignedDoctorDob.clear();
				if(p.currentRoom != -1) // Check if patient was in a room.
				{ rooms[p.currentRoom] = std::nullopt; } // Clear room that patient was in.
                syncPatientToBTree(p);
                dischargedPatients.push_back(p);
                std::cout << "  [Discharge] " << p.name << " (" << p.dob << ")\n"; // TODO: actually delete patient from B-Tree
            } else {
                stillActive.push_back(p);
            }
        }
        activePatients = std::move(stillActive);

        // 3. Return patients whose doctors' shifts have ended back to the patient queue
        for (auto& doc : doctorRoster) {
            if (doc.isBusy && !isOnShift(doc, currentHour)) {
                int pIdx = findPatientIndex(doc.currentPatientName,
                                            doc.currentPatientAge,
                                            doc.currentPatientDob);
                if (pIdx != -1) {
                    activePatients[pIdx].beingTreated = false; // Restore patient data to set for waiting patient.
					rooms[activePatients[pIdx].currentRoom] = std::nullopt; // Clear room patient was in.
					activePatients[pIdx].currentRoom = -1;
                    activePatients[pIdx].assignedDoctorName.clear();
                    activePatients[pIdx].assignedDoctorDob.clear();
                    syncPatientToBTree(activePatients[pIdx]);
                    std::cout << "  [Shift End -> Requeue] " << activePatients[pIdx].name
                              << " (Dr. " << doc.name << " off shift)\n";
                }
                doc.isBusy = false;
                doc.currentPatientName.clear();
                doc.currentPatientAge = 0;
                doc.currentPatientDob.clear();
                syncDoctorToBTree(doc);
            }
        }

        rebuildWaitQueue();

        // 4. Add newly arrived patients to queue and B-Tree (scheduled arrivals + random 0-2)
        for (auto it = scheduledPool.begin(); it != scheduledPool.end();) {
            if (it->arrivalTime == currentHour) {
                admitPatient(*it);
                it = scheduledPool.erase(it);
            } else {
                ++it;
            }
        }

        int extraArrivals = randomArrivalCount();
        for (int i = 0; i < extraArrivals; i++) {
            Patient p = generatePatient();
            admitPatient(p);
        }

        rebuildWaitQueue();

        // 5. Assign patients in queue to available on-shift doctors
        for (auto& doc : doctorRoster) {
            if (!doc.isBusy && isOnShift(doc, currentHour) && !waitQueue.empty()) {
                Patient topPatient = waitQueue.top();
                waitQueue.pop();

                int pIdx = findPatientIndex(topPatient.name, topPatient.age, topPatient.dob);
                if (pIdx != -1 && !activePatients[pIdx].beingTreated) { // Change patient data to reflect being treated.
                    activePatients[pIdx].beingTreated = true;
                    activePatients[pIdx].assignedDoctorName = doc.name;
                    activePatients[pIdx].assignedDoctorDob = doc.dob;
					for(unsigned int i = 0; i < rooms.size(); i++) { // Assigning room; check for empty room iteratively
						std::cout << "there are " << rooms.size() << " rooms, and i is " << i << "...";
						if(!rooms.at(i+1).has_value()) { // If rooms[i+1] is empty (room #s start at 1), assign patient to that room.
							activePatients[pIdx].currentRoom = i+1;
							rooms[i+1] = activePatients[pIdx];
							break; }
							// Currently no error handling for when no room is available,
							// # of rooms is same as # of doctors as described in the proposal, so this should be impossible.
					}
					std::cout << "[RAssign]" << activePatients[pIdx].name << " assigned to room " << activePatients[pIdx].currentRoom << "\n";
					
                    syncPatientToBTree(activePatients[pIdx]);

                    doc.isBusy = true;
                    doc.currentPatientName = activePatients[pIdx].name;
                    doc.currentPatientAge = activePatients[pIdx].age;
                    doc.currentPatientDob = activePatients[pIdx].dob;
                    syncDoctorToBTree(doc);

                    std::cout << "  [Assign] " << activePatients[pIdx].name
                              << " (Cond: " << activePatients[pIdx].conditionLevel << ")"
                              << " -> Dr. " << doc.name << " (Skill: " << doc.skillLevel << ")\n";
                }
            }
        }

        currentHour = (currentHour + 1) % 24;
    }
};

#endif