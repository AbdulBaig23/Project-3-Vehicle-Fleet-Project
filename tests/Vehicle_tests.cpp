#include <gtest/gtest.h>
#include "Vehicle.h"

#include <stdexcept>
#include <utility>

// Concrete subclass used to instantiate and test the abstract Vehicle class
class TestVehicle : public Vehicle {
public:
    TestVehicle(std::string vin, std::string make, std::string model, int year, int mileage, VehicleStatus status = VehicleStatus::AVAILABLE)
        : Vehicle(std::move(vin), std::move(make), std::move(model), year, mileage, status) {}

    // Implement the pure virtual function for testing purposes
    bool isServiceRequired() const override {
        // Example logic: service required if mileage exceeds 10,000
        return getMileage() > 10000;
    }
};

// Test fixture for shared vehicle setup (optional, but good practice)
class VehicleTest : public ::testing::Test {
protected:
    // You can set up common objects here if needed
};

// 1. Test Constructor and Getters with explicit status
TEST_F(VehicleTest, ConstructorAndGettersWithStatus) {
    TestVehicle vehicle("1HGCR2F83HA000123", "Honda", "Accord", 2017, 15000, VehicleStatus::IN_SERVICE);

    EXPECT_EQ(vehicle.getVin(), "1HGCR2F83HA000123");
    EXPECT_EQ(vehicle.getMake(), "Honda");
    EXPECT_EQ(vehicle.getModel(), "Accord");
    EXPECT_EQ(vehicle.getYear(), 2017);
    EXPECT_EQ(vehicle.getMileage(), 15000);
    EXPECT_EQ(vehicle.getStatus(), VehicleStatus::IN_SERVICE);
}

// 2. Test Constructor default parameter for VehicleStatus
TEST_F(VehicleTest, DefaultVehicleStatus) {
    TestVehicle vehicle("1234567890ABCDEFG", "Toyota", "Camry", 2021, 5000);

    // Should default to VehicleStatus::AVAILABLE as defined in the header
    EXPECT_EQ(vehicle.getStatus(), VehicleStatus::AVAILABLE);
}

// 3. Test updating mileage
TEST_F(VehicleTest, UpdateMileage) {
    TestVehicle vehicle("VIN123456789", "Ford", "F-150", 2020, 25000);

    EXPECT_EQ(vehicle.getMileage(), 25000);
    
    vehicle.updateMileage(26500);
    EXPECT_EQ(vehicle.getMileage(), 26500);
}

TEST_F(VehicleTest, AcceptsZeroInitialMileage) {
    const TestVehicle vehicle("VIN001", "Toyota", "Camry", 2021, 0);

    EXPECT_EQ(vehicle.getMileage(), 0);
}

TEST_F(VehicleTest, RejectsNegativeInitialMileage) {
    EXPECT_THROW(TestVehicle("VIN001", "Toyota", "Camry", 2021, -1), std::invalid_argument);
}

TEST_F(VehicleTest, AcceptsSameMileage) {
    TestVehicle vehicle("VIN001", "Toyota", "Camry", 2021, 10000);

    EXPECT_NO_THROW(vehicle.updateMileage(10000));
    EXPECT_EQ(vehicle.getMileage(), 10000);
}

TEST_F(VehicleTest, RejectsNegativeMileageUpdateAtZero) {
    TestVehicle vehicle("VIN001", "Toyota", "Camry", 2021, 0);

    EXPECT_THROW(vehicle.updateMileage(-1), std::invalid_argument);
    EXPECT_EQ(vehicle.getMileage(), 0);
}

TEST_F(VehicleTest, RejectsDecreaseAfterMileageIncrease) {
    TestVehicle vehicle("VIN001", "Toyota", "Camry", 2021, 10000);

    vehicle.updateMileage(12000);

    EXPECT_THROW(vehicle.updateMileage(11000), std::invalid_argument);
    EXPECT_EQ(vehicle.getMileage(), 12000);
}

// 4. Test changing vehicle status
TEST_F(VehicleTest, SetStatus) {
    TestVehicle vehicle("VIN987654321", "Tesla", "Model 3", 2022, 1200);

    EXPECT_EQ(vehicle.getStatus(), VehicleStatus::AVAILABLE);

    vehicle.setStatus(VehicleStatus::IN_SERVICE);
    EXPECT_EQ(vehicle.getStatus(), VehicleStatus::IN_SERVICE);

    vehicle.setStatus(VehicleStatus::OUT_OF_SERVICE);
    EXPECT_EQ(vehicle.getStatus(), VehicleStatus::OUT_OF_SERVICE);
}

// 5. Test pure virtual function implementation via base class pointer/reference
TEST_F(VehicleTest, PureVirtualServiceRequiredBehavior) {
    TestVehicle lowMileageVehicle("VIN001", "Subaru", "Outback", 2019, 4000);
    TestVehicle highMileageVehicle("VIN002", "Subaru", "Outback", 2019, 12000);

    // Test through the concrete object directly
    EXPECT_FALSE(lowMileageVehicle.isServiceRequired());
    EXPECT_TRUE(highMileageVehicle.isServiceRequired());

    // Test through polymorphism (Base class pointer)
    Vehicle* vPtr = &highMileageVehicle;
    EXPECT_TRUE(vPtr->isServiceRequired());
}

TEST_F(VehicleTest, LoggingServiceResetsDueMileageButKeepsScheduleAndHistory)
{
    Vehicle vehicle("VIN001", "Toyota", "Camry", 2021, 15000);

    vehicle.addMaintenanceSchedule(
        MaintenanceSchedule("Oil Change", 5000, 10000));

    EXPECT_TRUE(vehicle.isServiceRequired());

    const MaintenanceRecord record(
        "MR-001", "Oil Change", "2026-11-16", 15000, 5000);
    vehicle.logServiceEvent(record);

    ASSERT_EQ(vehicle.getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle.getMaintenanceHistory()[0].getRecordId(), "MR-001");

    ASSERT_EQ(vehicle.getMaintenanceSchedules().size(), 1u);
    EXPECT_EQ(vehicle.getMaintenanceSchedules()[0].getLastServiceMileage(), 15000);
    EXPECT_EQ(vehicle.getMaintenanceSchedules()[0].getIntervalMiles(), 5000);

    EXPECT_FALSE(vehicle.isServiceRequired());

    vehicle.updateMileage(19999);
    EXPECT_FALSE(vehicle.isServiceRequired());

    vehicle.updateMileage(20000);
    EXPECT_TRUE(vehicle.isServiceRequired());
}

TEST_F(VehicleTest, RejectsDuplicateServiceRecordIdsWithoutChangingHistory)
{
    Vehicle vehicle("VIN001", "Toyota", "Camry", 2021, 15000);
    const MaintenanceRecord record(
        "MR-001", "Inspection", "2026-11-16", 15000, 5000);
    vehicle.logServiceEvent(record);

    EXPECT_THROW(vehicle.logServiceEvent(record), std::invalid_argument);

    ASSERT_EQ(vehicle.getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle.getMaintenanceHistory()[0].getRecordId(), "MR-001");
}

TEST_F(VehicleTest, DuplicateRecordIdDoesNotUpdateMatchingSchedule)
{
    Vehicle vehicle("VIN001", "Toyota", "Camry", 2021, 15000);
    vehicle.addMaintenanceSchedule(
        MaintenanceSchedule("Oil Change", 5000, 10000));
    vehicle.logServiceEvent(MaintenanceRecord(
        "MR-001", "Oil Change", "2025-01-01", 12000, 5000));

    EXPECT_THROW(vehicle.logServiceEvent(MaintenanceRecord(
                     "MR-001", "Oil Change", "2025-02-01", 15000, 7000)),
                 std::invalid_argument);

    ASSERT_EQ(vehicle.getMaintenanceHistory().size(), 1u);
    ASSERT_EQ(vehicle.getMaintenanceSchedules().size(), 1u);
    EXPECT_EQ(vehicle.getMaintenanceSchedules()[0].getLastServiceMileage(), 12000);
}