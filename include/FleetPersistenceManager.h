#ifndef FLEET_PERSISTENCE_MANAGER_H
#define FLEET_PERSISTENCE_MANAGER_H

#include <string>

class FleetManager;

class FleetPersistenceManager
{
public:
    explicit FleetPersistenceManager(std::string filePath = "fleet_data.txt");

    // Returns false if the data file does not exist. A failed or invalid load
    // leaves the fleet unchanged and throws an exception.
    bool load(FleetManager& fleet) const;

    // Throws std::runtime_error if the file cannot be written.
    void save(const FleetManager& fleet) const;

private:
    std::string filePath;
};

#endif // FLEET_PERSISTENCE_MANAGER_H
