#include "FleetPersistenceManager.h"

#include "FleetManager.h"
#include "Sedan.h"
#include "Truck.h"
#include "Van.h"

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace
{
    const int fileVersion = 1;

    std::runtime_error invalidFileLine(std::size_t lineNumber,
        const std::string& reason)
    {
        return std::runtime_error(
            "Invalid fleet data at line " + std::to_string(lineNumber)
            + ": " + reason);
    }

    void requireNoTrailingData(std::istringstream& line,
        std::size_t lineNumber)
    {
        std::string extra;
        if (line >> extra) {
            throw invalidFileLine(lineNumber, "unexpected trailing data.");
        }
    }

    VehicleStatus parseStatus(int value, std::size_t lineNumber)
    {
        if (value < static_cast<int>(VehicleStatus::AVAILABLE)
            || value > static_cast<int>(VehicleStatus::OUT_OF_SERVICE)) {
            throw invalidFileLine(lineNumber, "unknown vehicle status.");
        }
        return static_cast<VehicleStatus>(value);
    }
}

FleetPersistenceManager::FleetPersistenceManager(std::string path)
    : filePath(std::move(path))
{
    if (filePath.empty()) {
        throw std::invalid_argument("Fleet data file path must not be empty.");
    }
}

bool FleetPersistenceManager::load(FleetManager& fleet) const
{
    errno = 0;
    std::ifstream input(filePath);
    if (!input.is_open()) {
        if (errno == ENOENT) {
            return false;
        }
        throw std::runtime_error("Unable to open fleet data file: " + filePath);
    }

    FleetManager loadedFleet;
    std::string text;
    std::size_t lineNumber = 0;
    bool hasHeader = false;

    while (std::getline(input, text)) {
        ++lineNumber;
        if (text.empty()) {
            continue;
        }

        std::istringstream line(text);
        if (!hasHeader) {
            std::string header;
            int version = 0;
            if (!(line >> header >> version) || header != "FLEET"
                || version != fileVersion) {
                throw invalidFileLine(lineNumber,
                    "expected a supported FLEET file header.");
            }
            requireNoTrailingData(line, lineNumber);
            hasHeader = true;
            continue;
        }

        std::string kind;
        if (!(line >> kind)) {
            throw invalidFileLine(lineNumber, "missing record type.");
        }

        if (kind == "VEHICLE") {
            std::string type, vin, make, model, plate;
            int year = 0;
            int mileage = 0;
            int statusValue = 0;
            if (!(line >> std::quoted(type) >> std::quoted(vin)
                >> std::quoted(make) >> std::quoted(model)
                >> year >> mileage >> statusValue >> std::quoted(plate))) {
                throw invalidFileLine(lineNumber, "invalid vehicle record.");
            }
            requireNoTrailingData(line, lineNumber);

            const VehicleStatus status = parseStatus(statusValue, lineNumber);
            std::unique_ptr<Vehicle> vehicle;
            if (type == "Vehicle") {
                vehicle = std::make_unique<Vehicle>(
                    vin, make, model, year, mileage, status);
            }
            else if (type == "Sedan") {
                vehicle = std::make_unique<Sedan>(
                    vin, make, model, year, mileage, status);
            }
            else if (type == "Truck") {
                vehicle = std::make_unique<Truck>(
                    vin, make, model, year, mileage, status, plate);
            }
            else if (type == "Van") {
                vehicle = std::make_unique<Van>(
                    vin, make, model, year, mileage, status, plate);
            }
            else {
                throw invalidFileLine(lineNumber, "unknown vehicle type.");
            }
            vehicle->setLicensePlate(plate);
            vehicle->maintenanceSchedules.clear();
            loadedFleet.addVehicle(std::move(vehicle));
        }
        else if (kind == "SCHEDULE") {
            std::string vin, name, lastServiceDate;
            int intervalMiles = 0;
            int lastServiceMileage = 0;
            int intervalDays = 0;
            if (!(line >> std::quoted(vin) >> std::quoted(name)
                >> intervalMiles >> lastServiceMileage >> intervalDays
                >> std::quoted(lastServiceDate))) {
                throw invalidFileLine(lineNumber, "invalid schedule record.");
            }
            requireNoTrailingData(line, lineNumber);

            const auto entry = loadedFleet.vehicles.find(vin);
            if (entry == loadedFleet.vehicles.end()) {
                throw invalidFileLine(lineNumber,
                    "vehicle data references an unknown VIN.");
            }
            Vehicle& vehicle = *entry->second;
            if (intervalDays == 0) {
                MaintenanceSchedule schedule(
                    name, intervalMiles, lastServiceMileage);
                if (!lastServiceDate.empty()) {
                    schedule.recordService(lastServiceMileage, lastServiceDate);
                }
                vehicle.addMaintenanceSchedule(schedule);
            }
            else {
                vehicle.addMaintenanceSchedule(MaintenanceSchedule(name,
                    intervalMiles, lastServiceMileage, intervalDays,
                    lastServiceDate));
            }
        }
        else if (kind == "RECORD") {
            std::string vin, recordId, serviceType, serviceDate;
            int mileageAtService = 0;
            std::int64_t costCents = 0;
            if (!(line >> std::quoted(vin) >> std::quoted(recordId)
                >> std::quoted(serviceType) >> std::quoted(serviceDate)
                >> mileageAtService >> costCents)) {
                throw invalidFileLine(lineNumber, "invalid service record.");
            }
            requireNoTrailingData(line, lineNumber);

            const auto entry = loadedFleet.vehicles.find(vin);
            if (entry == loadedFleet.vehicles.end()) {
                throw invalidFileLine(lineNumber,
                    "vehicle data references an unknown VIN.");
            }
            Vehicle& vehicle = *entry->second;
            for (const MaintenanceRecord& existing : vehicle.maintenanceHistory) {
                if (existing.getRecordId() == recordId) {
                    throw invalidFileLine(lineNumber,
                        "duplicate service record ID for vehicle.");
                }
            }
            vehicle.maintenanceHistory.emplace_back(recordId, serviceType,
                serviceDate, mileageAtService, costCents);
        }
        else {
            throw invalidFileLine(lineNumber, "unknown record type.");
        }
    }

    if (input.bad()) {
        throw std::runtime_error("Unable to read fleet data file: " + filePath);
    }
    if (!hasHeader) {
        throw invalidFileLine(lineNumber == 0 ? 1 : lineNumber,
            "missing FLEET file header.");
    }

    fleet.vehicles.swap(loadedFleet.vehicles);
    return true;
}

void FleetPersistenceManager::save(const FleetManager& fleet) const
{
    std::ofstream output(filePath, std::ios::trunc);
    if (!output.is_open()) {
        throw std::runtime_error("Unable to open fleet data file for writing: "
            + filePath);
    }

    output << "FLEET " << fileVersion << '\n';
    for (const Vehicle* vehicle : fleet.listVehicles()) {
        output << "VEHICLE " << std::quoted(vehicle->getVehicleType()) << ' '
            << std::quoted(vehicle->getVin()) << ' '
            << std::quoted(vehicle->getMake()) << ' '
            << std::quoted(vehicle->getModel()) << ' '
            << vehicle->getYear() << ' ' << vehicle->getMileage() << ' '
            << static_cast<int>(vehicle->getStatus()) << ' '
            << std::quoted(vehicle->getLicensePlate()) << '\n';

        for (const MaintenanceSchedule& schedule :
            vehicle->getMaintenanceSchedules()) {
            output << "SCHEDULE " << std::quoted(vehicle->getVin()) << ' '
                << std::quoted(schedule.getServiceName()) << ' '
                << schedule.getIntervalMiles() << ' '
                << schedule.getLastServiceMileage() << ' '
                << schedule.getIntervalDays() << ' '
                << std::quoted(schedule.getLastServiceDate()) << '\n';
        }

        for (const MaintenanceRecord& record :
            vehicle->getMaintenanceHistory()) {
            output << "RECORD " << std::quoted(vehicle->getVin()) << ' '
                << std::quoted(record.getRecordId()) << ' '
                << std::quoted(record.getServiceType()) << ' '
                << std::quoted(record.getServiceDate()) << ' '
                << record.getMileageAtService() << ' '
                << record.getCostCents() << '\n';
        }
    }

    output.flush();
    if (!output) {
        throw std::runtime_error("Unable to write fleet data file: " + filePath);
    }
}
