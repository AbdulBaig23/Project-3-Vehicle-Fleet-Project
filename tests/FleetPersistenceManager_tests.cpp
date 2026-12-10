#include <gtest/gtest.h>

#include "FleetManager.h"
#include "FleetPersistenceManager.h"
#include "MaintenanceRecord.h"
#include "Sedan.h"
#include "Truck.h"

#include <cstdio>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>

namespace
{
    const char* persistenceTestFile = "FleetPersistenceManagerTest_data.txt";
}

TEST(FleetPersistenceManagerTest, SavesAndRestoresVehiclesSchedulesAndHistory)
{
    std::remove(persistenceTestFile);
    FleetPersistenceManager persistence(persistenceTestFile);
    FleetManager original;

    auto sedan = std::make_unique<Sedan>(
        "VIN-SEDAN", "Toyota", "Camry", 2021, 15000,
        VehicleStatus::IN_SERVICE);
    sedan->setLicensePlate("SEDAN-1");
    original.addVehicle(std::move(sedan));
    original.logServiceEvent("VIN-SEDAN",
        MaintenanceRecord("RECORD-1", "Oil and Filter Change",
            "2025-06-30", 15000, 12500));

    original.addVehicle(std::make_unique<Truck>("VIN-TRUCK", "Ford", "F-150",
        2022, 20000, VehicleStatus::OUT_OF_SERVICE, "TRUCK-1", "2025-01-01"));

    persistence.save(original);

    FleetManager restored;
    ASSERT_TRUE(persistence.load(restored));
    ASSERT_EQ(restored.listVehicles().size(), 2u);

    const Vehicle* restoredSedan = restored.findVehicle("VIN-SEDAN");
    ASSERT_NE(restoredSedan, nullptr);
    EXPECT_EQ(restoredSedan->getVehicleType(), "Sedan");
    EXPECT_EQ(restoredSedan->getMake(), "Toyota");
    EXPECT_EQ(restoredSedan->getModel(), "Camry");
    EXPECT_EQ(restoredSedan->getMileage(), 15000);
    EXPECT_EQ(restoredSedan->getStatus(), VehicleStatus::IN_SERVICE);
    EXPECT_EQ(restoredSedan->getLicensePlate(), "SEDAN-1");
    ASSERT_EQ(restoredSedan->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(restoredSedan->getMaintenanceHistory()[0].getRecordId(),
        "RECORD-1");
    EXPECT_EQ(restoredSedan->getMaintenanceHistory()[0].getCostCents(), 12500);
    ASSERT_EQ(restoredSedan->getMaintenanceSchedules().size(), 6u);
    EXPECT_EQ(restoredSedan->getMaintenanceSchedules()[0].getLastServiceMileage(),
        15000);
    EXPECT_EQ(restoredSedan->getMaintenanceSchedules()[0].getLastServiceDate(),
        "2025-06-30");

    const Vehicle* restoredTruck = restored.findVehicle("VIN-TRUCK");
    ASSERT_NE(restoredTruck, nullptr);
    EXPECT_EQ(restoredTruck->getVehicleType(), "Truck");
    EXPECT_EQ(restoredTruck->getStatus(), VehicleStatus::OUT_OF_SERVICE);
    EXPECT_EQ(restoredTruck->getLicensePlate(), "TRUCK-1");
    ASSERT_EQ(restoredTruck->getMaintenanceSchedules().size(), 6u);
    EXPECT_EQ(restoredTruck->getMaintenanceSchedules()[0].getLastServiceDate(),
        "2025-01-01");

    std::remove(persistenceTestFile);
}

TEST(FleetPersistenceManagerTest, MissingFileLeavesFleetUnchanged)
{
    std::remove(persistenceTestFile);
    FleetPersistenceManager persistence(persistenceTestFile);
    FleetManager fleet;
    fleet.addVehicle(std::make_unique<Sedan>(
        "VIN-KEEP", "Honda", "Civic", 2020, 1000));

    EXPECT_FALSE(persistence.load(fleet));
    ASSERT_EQ(fleet.listVehicles().size(), 1u);
    EXPECT_NE(fleet.findVehicle("VIN-KEEP"), nullptr);
}

TEST(FleetPersistenceManagerTest, InvalidFileDoesNotReplaceExistingFleet)
{
    {
        std::ofstream output(persistenceTestFile);
        ASSERT_TRUE(output.is_open());
        output << "FLEET 99\n";
    }

    FleetPersistenceManager persistence(persistenceTestFile);
    FleetManager fleet;
    fleet.addVehicle(std::make_unique<Sedan>(
        "VIN-KEEP", "Honda", "Civic", 2020, 1000));

    EXPECT_THROW(persistence.load(fleet), std::runtime_error);
    ASSERT_EQ(fleet.listVehicles().size(), 1u);
    EXPECT_NE(fleet.findVehicle("VIN-KEEP"), nullptr);

    std::remove(persistenceTestFile);
}

TEST(FleetPersistenceManagerTest, RejectsDuplicateRecordIdsWithinAVehicleHistory)
{
    {
        std::ofstream output(persistenceTestFile);
        ASSERT_TRUE(output.is_open());
        output << "FLEET 1\n"
            << "VEHICLE \"Sedan\" \"VIN-DUP\" \"Toyota\" \"Camry\" "
            << "2021 1000 0 \"\"\n"
            << "RECORD \"VIN-DUP\" \"MR-001\" \"Oil and Filter Change\" "
            << "\"2025-01-01\" 1000 0\n"
            << "RECORD \"VIN-DUP\" \"MR-001\" \"Oil and Filter Change\" "
            << "\"2025-01-02\" 1000 0\n";
    }

    FleetPersistenceManager persistence(persistenceTestFile);
    FleetManager fleet;
    fleet.addVehicle(std::make_unique<Sedan>(
        "VIN-KEEP", "Honda", "Civic", 2020, 1000));

    EXPECT_THROW(persistence.load(fleet), std::runtime_error);
    ASSERT_EQ(fleet.listVehicles().size(), 1u);
    EXPECT_NE(fleet.findVehicle("VIN-KEEP"), nullptr);

    std::remove(persistenceTestFile);
}

TEST(FleetPersistenceManagerTest, AllowsSameRecordIdInDifferentVehicleHistories)
{
    {
        std::ofstream output(persistenceTestFile);
        ASSERT_TRUE(output.is_open());
        output << "FLEET 1\n"
            << "VEHICLE \"Sedan\" \"VIN-FIRST\" \"Toyota\" \"Camry\" "
            << "2021 1000 0 \"\"\n"
            << "VEHICLE \"Sedan\" \"VIN-SECOND\" \"Honda\" \"Civic\" "
            << "2022 1000 0 \"\"\n"
            << "RECORD \"VIN-FIRST\" \"MR-SHARED\" \"Oil and Filter Change\" "
            << "\"2025-01-01\" 1000 0\n"
            << "RECORD \"VIN-SECOND\" \"MR-SHARED\" \"Oil and Filter Change\" "
            << "\"2025-01-01\" 1000 0\n";
    }

    FleetPersistenceManager persistence(persistenceTestFile);
    FleetManager fleet;

    ASSERT_TRUE(persistence.load(fleet));

    ASSERT_EQ(fleet.findVehicle("VIN-FIRST")->getMaintenanceHistory().size(), 1u);
    ASSERT_EQ(fleet.findVehicle("VIN-SECOND")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-FIRST")
                  ->getMaintenanceHistory()[0].getRecordId(),
              "MR-SHARED");
    EXPECT_EQ(fleet.findVehicle("VIN-SECOND")
                  ->getMaintenanceHistory()[0].getRecordId(),
              "MR-SHARED");

    std::remove(persistenceTestFile);
}
