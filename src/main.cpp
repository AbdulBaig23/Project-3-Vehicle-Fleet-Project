#include "FleetManager.h"
#include "FleetPersistenceManager.h"
#include "Checker.h"
#include "Sedan.h"
#include "ServiceDate.h"
#include "Truck.h"
#include "Van.h"

#include <cstdint>
#include <exception>
#include <iomanip>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

using namespace std;

#ifndef FLEET_DATA_FILE_PATH
#define FLEET_DATA_FILE_PATH "fleet_data.txt"
#endif

// Converts VehicleStatus value to a readable vehicle status
const char* statusName(VehicleStatus status)
{
    switch (status) {
    case VehicleStatus::AVAILABLE: return "Available";
    case VehicleStatus::IN_SERVICE: return "In service";
    case VehicleStatus::OUT_OF_SERVICE: return "Out of service";
    }
    return "Unknown";
}

// Prints a vehicle's information. Also shows if service is due
void printVehicle(const Vehicle& vehicle)
{
    cout << vehicle.getVehicleType() << " | " << vehicle.getYear() << ' '
        << vehicle.getMake() << ' ' << vehicle.getModel()
        << " | VIN: " << vehicle.getVin()
        << " | Mileage: " << vehicle.getMileage()
        << " | Status: " << statusName(vehicle.getStatus());
    if (!vehicle.getLicensePlate().empty()) {
        cout << " | Plate: " << vehicle.getLicensePlate();
    }
    if (vehicle.isServiceRequired()) {
        cout << " | SERVICE DUE";
    }
    cout << '\n';
}

// Provides a list of registered vehicles
// Tells user if the list is empty
void listVehicles(const FleetManager& fleet)
{
    const auto vehicles = fleet.listVehicles();
    if (vehicles.empty()) {
        cout << "No vehicles are registered.\n";
        return;
    }
    for (const Vehicle* vehicle : vehicles) {
        printVehicle(*vehicle);
    }
}

// Prompts for vehicle type and details, creates a vehicle of its respective type, and adds it to the fleet
// returns false if input ends
bool registerVehicle(FleetManager& fleet)
{
    int type = 0;
    while (true) {
        cout << "1. Sedan\n2. Truck\n3. Van\n";
        if (!readInteger("Vehicle type: ", type)) {
            return false;
        }
        if (type >= 1 && type <= 3) {
            break;
        }
        cout << "Choose 1, 2, or 3.\n";
    }

    string vin, make, model, plate;
    int year = 0, mileage = 0;

    while (true) {
        if (!readLine("VIN: ", vin)) {
            return false;
        }
        if (isBlank(vin)) {
            cout << "VIN must not be blank.\n";
            continue;
        }
        if (fleet.findVehicle(vin)) {
            cout << "A vehicle with this VIN is already registered.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readLine("Make: ", make)) {
            return false;
        }
        if (isBlank(make)) {
            cout << "Make must not be blank.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readLine("Model: ", model)) {
            return false;
        }
        if (isBlank(model)) {
            cout << "Model must not be blank.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readInteger("Year: ", year)) {
            return false;
        }
        if (year < 0) {
            cout << "Year must not be negative.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readInteger("Mileage: ", mileage)) {
            return false;
        }
        if (mileage < 0) {
            cout << "Initial mileage must not be negative.\n";
            continue;
        }
        break;
    }

    if (!readLine("License plate (optional): ", plate)) {
        return false;
    }

    unique_ptr<Vehicle> vehicle;
    if (type == 1) {
        vehicle = make_unique<Sedan>(vin, make, model, year, mileage);
    }
    else if (type == 2) {
        vehicle = make_unique<Truck>(vin, make, model, year, mileage);
    }
    else {
        vehicle = make_unique<Van>(vin, make, model, year, mileage);
    }
    vehicle->setLicensePlate(plate);
    fleet.addVehicle(move(vehicle));
    cout << "Vehicle registered.\n";
    return true;
}

// Prints vehicle summary, maintenance schedule, and due status
// Also prints service history and costs
void showVehicleDetails(const Vehicle& vehicle)
{
    printVehicle(vehicle);
    const string today = fleet_detail::todayUtc();

    cout << "\nMaintenance schedule:\n";
    for (const MaintenanceSchedule& schedule : vehicle.getMaintenanceSchedules()) {
        cout << "  " << schedule.getServiceName()
            << " | every " << schedule.getIntervalMiles() << " miles";
        if (schedule.getIntervalDays() > 0) {
            cout << " / " << schedule.getIntervalDays() << " days";
        }
        cout << " | last service at " << schedule.getLastServiceMileage()
            << " miles";
        if (!schedule.getLastServiceDate().empty()) {
            cout << " on " << schedule.getLastServiceDate();
        }
        if (schedule.isOverdue(vehicle.getMileage(), today)) {
            cout << " | DUE";
        }
        cout << '\n';
    }

    const auto& history = vehicle.getMaintenanceHistory();
    cout << "\nCompleted service history:\n";
    if (history.empty()) {
        cout << "  No service records.\n";
        return;
    }
    for (const MaintenanceRecord& record : history) {
        cout << "  " << record.getRecordId() << " | "
            << record.getServiceType() << " | " << record.getServiceDate()
            << " | " << record.getMileageAtService() << " miles | $"
            << fixed << setprecision(2)
            << static_cast<double>(record.getCostCents()) / 100.0 << '\n';
    }
}

// Searches for a vehicle via VIN number, and displays its details
void viewVehicle(const FleetManager& fleet)
{
    string vin;
    if (!readLine("VIN: ", vin)) {
        return;
    }
    const Vehicle* vehicle = fleet.findVehicle(vin);
    if (!vehicle) {
        cout << "No vehicle is registered with that VIN.\n";
        return;
    }
    showVehicleDetails(*vehicle);
}

// Searches for a vehicle via VIN number, and allows user to update mileage/status
void updateVehicle(FleetManager& fleet)
{
    string vin;
    if (!readLine("VIN: ", vin)) {
        return;
    }
    const Vehicle* vehicle = fleet.findVehicle(vin);
    if (!vehicle) {
        cout << "No vehicle is registered with that VIN.\n";
        return;
    }

    int choice = 0;
    cout << "1. Update mileage\n2. Update status\n";
    if (!readInteger("Update option: ", choice)) {
        return;
    }
    if (choice == 1) {
        int mileage = 0;
        if (readInteger("New mileage: ", mileage)) {
            fleet.updateMileage(vin, mileage);
            cout << "Mileage updated.\n";
        }
    }
    else if (choice == 2) {
        VehicleStatus status;
        if (readStatus(status)) {
            fleet.setVehicleStatus(vin, status);
            cout << "Status updated.\n";
        }
    }
    else {
        cout << "Invalid update option.\n";
    }
}

// Creates a service log that is saved to the fleet manager
void logService(FleetManager& fleet)
{
    string vin, recordId, serviceType, date;
    int mileage = 0;
    int64_t costCents = 0;
    const Vehicle* vehicle = nullptr;

    while (true) {
        if (!readLine("VIN: ", vin)) {
            return;
        }
        if (isBlank(vin)) {
            cout << "VIN must not be blank.\n";
            continue;
        }
        vehicle = fleet.findVehicle(vin);
        if (!vehicle) {
            cout << "No vehicle is registered with that VIN.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readLine("Record ID: ", recordId)) {
            return;
        }
        if (isBlank(recordId)) {
            cout << "Record ID must not be blank.\n";
            continue;
        }
        bool duplicateRecordId = false;
        for (const MaintenanceRecord& record : vehicle->getMaintenanceHistory()) {
            if (record.getRecordId() == recordId) {
                duplicateRecordId = true;
                break;
            }
        }
        if (duplicateRecordId) {
            cout << "A service record with this ID already exists for this vehicle.\n";
            continue;
        }
        break;
    }

    const MaintenanceSchedule* matchingSchedule = nullptr;
    while (true) {
        cout << "Available service types:\n";
        for (const MaintenanceSchedule& schedule : vehicle->getMaintenanceSchedules()) {
            cout << "  " << schedule.getServiceName() << '\n';
        }
        if (!readLine("Service type: ", serviceType)) {
            return;
        }
        if (isBlank(serviceType)) {
            cout << "Service type must not be blank.\n";
            continue;
        }
        matchingSchedule = nullptr;
        for (const MaintenanceSchedule& schedule : vehicle->getMaintenanceSchedules()) {
            if (schedule.getServiceName() == serviceType) {
                matchingSchedule = &schedule;
                break;
            }
        }
        if (!matchingSchedule) {
            cout << "Service type must match one of this vehicle's maintenance schedule names.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readLine("Service date (YYYY-MM-DD): ", date)) {
            return;
        }
        try {
            fleet_detail::serviceDay(date);
        }
        catch (const invalid_argument&) {
            cout << "Service date must be a valid date in YYYY-MM-DD format.\n";
            continue;
        }
        if (date > fleet_detail::todayUtc()) {
            cout << "Completed service cannot have a future date.\n";
            continue;
        }
        if (matchingSchedule && matchingSchedule->getIntervalDays() > 0
            && date < matchingSchedule->getLastServiceDate()) {
            cout << "Service date precedes the last service.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readInteger("Mileage at service: ", mileage)) {
            return;
        }
        if (mileage < 0) {
            cout << "Mileage at service must not be negative.\n";
            continue;
        }
        if (mileage > vehicle->getMileage()) {
            cout << "Service mileage cannot be greater than current vehicle mileage.\n";
            continue;
        }
        if (matchingSchedule
            && mileage < matchingSchedule->getLastServiceMileage()) {
            cout << "Service mileage precedes the last recorded service.\n";
            continue;
        }
        break;
    }

    while (true) {
        if (!readInt64("Cost in cents: ", costCents)) {
            return;
        }
        if (costCents < 0) {
            cout << "Service cost in cents must not be negative.\n";
            continue;
        }
        break;
    }

    const MaintenanceRecord record(recordId, serviceType, date, mileage, costCents);
    fleet.logServiceEvent(vin, record);
    cout << "Service record saved.\n";
}

// Displays all vehicles that are due service
void listVehiclesNeedingService(const FleetManager& fleet)
{
    const auto vehicles = fleet.getVehiclesNeedingService();
    if (vehicles.empty()) {
        cout << "No vehicles currently need service.\n";
        return;
    }
    for (const Vehicle* vehicle : vehicles) {
        printVehicle(*vehicle);
    }
}

// Searches for a vehicle via VIN number, and removes it from the fleet
void removeVehicle(FleetManager& fleet)
{
    string vin;
    if (!readLine("VIN to remove: ", vin)) {
        return;
    }
    if (fleet.removeVehicle(vin)) {
        cout << "Vehicle removed.\n";
    }
    else {
        cout << "No vehicle is registered with that VIN.\n";
    }
}

// Main menu UI
void printMenu()
{
    cout << "\n------ Vehicle Fleet Maintenance Manager ------\n"
        << "1. List vehicles\n"
        << "2. Register vehicle\n"
        << "3. View vehicle details and service history\n"
        << "4. Update vehicle information\n"
        << "5. Log completed service\n"
        << "6. List vehicles needing service\n"
        << "7. Remove vehicle\n"
        << "8. Exit\n";
}

int main()
{
    FleetManager fleet;
    FleetPersistenceManager persistence(FLEET_DATA_FILE_PATH);
    try {
        persistence.load(fleet);
    }
    catch (const exception& error) {
        cout << "Unable to load fleet data: " << error.what() << '\n';
        return 1;
    }

    cout << "Vehicle Fleet Maintenance Manager\n"
        << "Fleet data is loaded from and saved to fleet_data.txt.\n";

    while (true) {
        printMenu();
        int choice = 0;
        if (!readInteger("Choose an option: ", choice)) {
            cout << "\nExiting.\n";
            return 0;
        }

        try {
            switch (choice) {
            case 1: listVehicles(fleet); break;
            case 2:
                if (!registerVehicle(fleet)) {
                    cout << "\nExiting.\n";
                    return 0;
                }
                persistence.save(fleet);
                break;
            case 3: viewVehicle(fleet); break;
            case 4:
                updateVehicle(fleet);
                persistence.save(fleet);
                break;
            case 5:
                logService(fleet);
                persistence.save(fleet);
                break;
            case 6: listVehiclesNeedingService(fleet); break;
            case 7:
                removeVehicle(fleet);
                persistence.save(fleet);
                break;
            case 8:
                persistence.save(fleet);
                cout << "Exiting.\n";
                return 0;
            default:
                cout << "Choose an option from 1 through 8.\n";
                break;
            }
        }
        catch (const exception& error) {
            cout << "Operation failed: " << error.what() << '\n';
        }
    }
}
