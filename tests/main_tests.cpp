#include <gtest/gtest.h>

#include <cstdio>

#define main vehicle_fleet_application_main
#include "../src/main.cpp"
#undef main

class ConsoleRedirect
{
public:
    explicit ConsoleRedirect(const string& input)
        : input_(input),
          oldCinState_(cin.rdstate()),
          oldCoutState_(cout.rdstate()),
          oldCoutFlags_(cout.flags()),
          oldCoutPrecision_(cout.precision()),
          oldCin_(cin.rdbuf(input_.rdbuf())),
          oldCout_(cout.rdbuf(output_.rdbuf()))
    {
        std::remove(FLEET_DATA_FILE_PATH);
    }

    ~ConsoleRedirect()
    {
        cin.rdbuf(oldCin_);
        cin.clear(oldCinState_);
        cout.rdbuf(oldCout_);
        cout.clear(oldCoutState_);
        cout.flags(oldCoutFlags_);
        cout.precision(oldCoutPrecision_);
        std::remove(FLEET_DATA_FILE_PATH);
    }

    string output() const
    {
        return output_.str();
    }

private:
    istringstream input_;
    ostringstream output_;
    ios::iostate oldCinState_;
    ios::iostate oldCoutState_;
    ios::fmtflags oldCoutFlags_;
    streamsize oldCoutPrecision_;
    streambuf* oldCin_;
    streambuf* oldCout_;
};

TEST(MainInputTest, ReadsAWholeLineAndReturnsFalseAtEndOfInput)
{
    ConsoleRedirect console("vehicle details\n");
    string value;

    EXPECT_TRUE(readLine("Input: ", value));
    EXPECT_EQ(value, "vehicle details");
    EXPECT_FALSE(readLine("Input: ", value));
}

TEST(MainInputTest, RetriesInvalidAndOutOfRangeIntegers)
{
    const string input = "not a number\n"
        + to_string(static_cast<long long>(numeric_limits<int>::max()) + 1)
        + "\n42\n";
    ConsoleRedirect console(input);
    int value = 0;

    ASSERT_TRUE(readInteger("Number: ", value));

    EXPECT_EQ(value, 42);
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
    EXPECT_NE(console.output().find("Please enter a whole number."),
              console.output().rfind("Please enter a whole number."));
}

TEST(MainInputTest, RetriesInvalidInt64Input)
{
    ConsoleRedirect console("12 cents\n1234567890123\n");
    int64_t value = 0;

    ASSERT_TRUE(readInt64("Cost: ", value));

    EXPECT_EQ(value, 1234567890123LL);
    EXPECT_NE(console.output().find("Please enter a whole number of cents."),
              string::npos);
}

TEST(MainInputTest, RetriesBelowMinimumIntThenAcceptsIntMinimum)
{
    ConsoleRedirect console(
        "-2147483649\n" + to_string(numeric_limits<int>::min()) + "\n");
    int value = 0;

    ASSERT_TRUE(readInteger("Number: ", value));

    EXPECT_EQ(value, numeric_limits<int>::min());
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
}

TEST(MainInputTest, RetriesInt64OverflowThenAcceptsInt64Maximum)
{
    ConsoleRedirect console(
        "9223372036854775808\n9223372036854775807\n");
    int64_t value = 0;

    ASSERT_TRUE(readInt64("Cost: ", value));

    EXPECT_EQ(value, numeric_limits<int64_t>::max());
    EXPECT_NE(console.output().find("Please enter a whole number of cents."),
              string::npos);
}

TEST(MainInputTest, RetriesInvalidStatusChoice)
{
    ConsoleRedirect console("4\n3\n");
    VehicleStatus status = VehicleStatus::AVAILABLE;

    ASSERT_TRUE(readStatus(status));

    EXPECT_EQ(status, VehicleStatus::OUT_OF_SERVICE);
    EXPECT_NE(console.output().find("Choose 1, 2, or 3."), string::npos);
}

TEST(MainInputTest, ReturnsFalseWhenIntegerInputEnds)
{
    ConsoleRedirect console("");
    int value = 0;

    EXPECT_FALSE(readInteger("Number: ", value));
}

TEST(MainUiTest, RegistersEachVehicleTypeAndRetriesAnInvalidType)
{
    ConsoleRedirect console(
        "0\n1\nVIN-SEDAN\nToyota\nCamry\n2021\n10000\n\n"
        "2\nVIN-TRUCK\nFord\nF-150\n2022\n20000\nPLATE-T\n"
        "3\nVIN-VAN\nHonda\nOdyssey\n2023\n30000\nPLATE-V\n");
    FleetManager fleet;

    EXPECT_TRUE(registerVehicle(fleet));
    EXPECT_TRUE(registerVehicle(fleet));
    EXPECT_TRUE(registerVehicle(fleet));

    EXPECT_NE(dynamic_cast<const Sedan*>(fleet.findVehicle("VIN-SEDAN")), nullptr);
    EXPECT_NE(dynamic_cast<const Truck*>(fleet.findVehicle("VIN-TRUCK")), nullptr);
    EXPECT_NE(dynamic_cast<const Van*>(fleet.findVehicle("VIN-VAN")), nullptr);
    EXPECT_EQ(fleet.listVehicles().size(), 3u);
    EXPECT_NE(console.output().find("Choose 1, 2, or 3."), string::npos);
}

TEST(MainUiTest, RegistrationRetriesAtEachInvalidField)
{
    ConsoleRedirect console(
        "1\n\nVIN-RETRY\n\nHonda\n\nAccord\nnot-a-year\n-2021\n2021\n"
        "not-mileage\n-100\n1000\n\n");
    FleetManager fleet;

    EXPECT_TRUE(registerVehicle(fleet));
    const Vehicle* vehicle = fleet.findVehicle("VIN-RETRY");
    ASSERT_NE(vehicle, nullptr);
    EXPECT_EQ(vehicle->getYear(), 2021);
    EXPECT_EQ(vehicle->getMileage(), 1000);

    const string output = console.output();
    EXPECT_NE(output.find("VIN must not be blank."), string::npos);
    EXPECT_NE(output.find("Make must not be blank."), string::npos);
    EXPECT_NE(output.find("Model must not be blank."), string::npos);
    EXPECT_NE(output.find("Year must not be negative."), string::npos);
    EXPECT_NE(output.find("Initial mileage must not be negative."), string::npos);
    EXPECT_NE(output.find("Please enter a whole number."), string::npos);
    EXPECT_NE(output.find("Please enter a whole number."),
              output.rfind("Please enter a whole number."));
}

TEST(MainUiTest, RegistrationRetriesDuplicateVinWithoutLeavingVinPrompt)
{
    ConsoleRedirect console(
        "1\nVIN-TAKEN\nVIN-NEW\nHonda\nCivic\n2024\n0\n\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-TAKEN", "Toyota", "Camry", 2021, 10000));

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_NE(fleet.findVehicle("VIN-TAKEN"), nullptr);
    EXPECT_NE(fleet.findVehicle("VIN-NEW"), nullptr);
    EXPECT_NE(console.output().find("A vehicle with this VIN is already registered."),
              string::npos);
    EXPECT_LT(console.output().find("A vehicle with this VIN is already registered."),
              console.output().find("Make: "));
}

TEST(MainUiTest, ApplicationContinuesRegistrationAfterBlankVin)
{
    ConsoleRedirect console(
        "2\n1\n\nVIN-VALID\nToyota\nCamry\n2021\n10000\n\n1\n8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("VIN must not be blank."), string::npos);
    EXPECT_NE(output.find("Vehicle registered."), string::npos);
    EXPECT_NE(output.find("Sedan | 2021 Toyota Camry | VIN: VIN-VALID"),
              string::npos);
    EXPECT_NE(output.find("Exiting."), string::npos);
}

TEST(MainUiTest, RegistrationReturnsFalseWhenInputEndsBeforeVehicleType)
{
    ConsoleRedirect console("");
    FleetManager fleet;

    EXPECT_FALSE(registerVehicle(fleet));
    EXPECT_TRUE(fleet.listVehicles().empty());
}

TEST(MainUiTest, RegistrationRetriesMalformedAndOutOfRangeVehicleTypes)
{
    ConsoleRedirect console(
        "not-a-type\n2147483648\n-1\n3\nVIN-VAN\nHonda\nOdyssey\n2023\n"
        "30000\nPLATE-V\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_NE(dynamic_cast<const Van*>(fleet.findVehicle("VIN-VAN")), nullptr);
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
    EXPECT_NE(console.output().find("Choose 1, 2, or 3."), string::npos);
}

TEST(MainUiTest, RegistrationReturnsFalseWhenInputEndsAfterVehicleType)
{
    ConsoleRedirect console("1\n");
    FleetManager fleet;

    EXPECT_FALSE(registerVehicle(fleet));
    EXPECT_TRUE(fleet.listVehicles().empty());
}

TEST(MainUiTest, RegistrationRetriesWhitespaceOnlyVin)
{
    ConsoleRedirect console(
        "1\n \t \nVIN-WHITESPACE\nToyota\nCamry\n2024\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_NE(fleet.findVehicle("VIN-WHITESPACE"), nullptr);
    EXPECT_NE(console.output().find("VIN must not be blank."), string::npos);
}

TEST(MainUiTest, RegistrationRetriesRepeatedDuplicateVins)
{
    ConsoleRedirect console(
        "1\nVIN-EXISTING\nVIN-EXISTING\nVIN-NEW\nHonda\nCivic\n2024\n100\n\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EXISTING", "Toyota", "Camry", 2021, 10000));

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.listVehicles().size(), 2u);
    EXPECT_NE(fleet.findVehicle("VIN-NEW"), nullptr);
    const string output = console.output();
    const string message = "A vehicle with this VIN is already registered.";
    EXPECT_NE(output.find(message), string::npos);
    EXPECT_NE(output.find(message), output.rfind(message));
}

TEST(MainUiTest, RegistrationReturnsFalseWhenInputEndsAfterVin)
{
    ConsoleRedirect console("1\nVIN-NO-MAKE\n");
    FleetManager fleet;

    EXPECT_FALSE(registerVehicle(fleet));
    EXPECT_TRUE(fleet.listVehicles().empty());
}

TEST(MainUiTest, ServiceLogRetriesInvalidFieldsAtEachPrompt)
{
    const string today = fleet_detail::todayUtc();
    ConsoleRedirect console(
        "VIN-MISSING\n \t \nVIN-SERVICE\n"
        "\nMR-RETRY\n"
        " \t\nOil and Filter Change\n"
        "2024-02-30\n9999-12-31\n" + today + "\n"
        "-1\n1000\n-1\n500\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-SERVICE", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-SERVICE");
    ASSERT_NE(vehicle, nullptr);
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getRecordId(), "MR-RETRY");
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceType(),
              "Oil and Filter Change");
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceDate(), today);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getMileageAtService(), 1000);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getCostCents(), 500);

    const string output = console.output();
    EXPECT_NE(output.find("No vehicle is registered with that VIN."), string::npos);
    EXPECT_NE(output.find("VIN must not be blank."), string::npos);
    EXPECT_NE(output.find("Record ID must not be blank."), string::npos);
    EXPECT_NE(output.find("Service type must not be blank."), string::npos);
    EXPECT_NE(output.find("Service date must be a valid date in YYYY-MM-DD format."),
              string::npos);
    EXPECT_NE(output.find("Completed service cannot have a future date."),
              string::npos);
    EXPECT_NE(output.find("Mileage at service must not be negative."),
              string::npos);
    EXPECT_NE(output.find("Service cost in cents must not be negative."),
              string::npos);
    EXPECT_NE(output.find("Service record saved."), string::npos);
}

TEST(MainUiTest, ServiceLogRetriesMileageAndDateInvalidForMatchingSchedule)
{
    ConsoleRedirect console(
        "VIN-SCHEDULE\nMR-SCHEDULE\nAnnual Inspection\n"
        "2024-12-31\n2025-01-01\n"
        "4000\n10001\n6000\n500\n");
    FleetManager fleet;
    auto vehicle = make_unique<Sedan>(
        "VIN-SCHEDULE", "Toyota", "Camry", 2021, 10000);
    vehicle->addMaintenanceSchedule(
        MaintenanceSchedule("Annual Inspection", 10000, 5000, 365, "2025-01-01"));
    fleet.addVehicle(move(vehicle));

    logService(fleet);

    const Vehicle* loggedVehicle = fleet.findVehicle("VIN-SCHEDULE");
    ASSERT_NE(loggedVehicle, nullptr);
    ASSERT_EQ(loggedVehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getServiceDate(), "2025-01-01");
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getMileageAtService(), 6000);

    const string output = console.output();
    EXPECT_NE(output.find("Service date precedes the last service."), string::npos);
    EXPECT_NE(output.find("Service mileage precedes the last recorded service."),
              string::npos);
    EXPECT_NE(output.find("Service mileage cannot be greater than current vehicle mileage."),
              string::npos);
    EXPECT_NE(output.find("Service record saved."), string::npos);
}

TEST(MainUiTest, ServiceLogStopsAtVinPromptWhenInputEnds)
{
    ConsoleRedirect console("");
    FleetManager fleet;

    logService(fleet);

    EXPECT_EQ(console.output().find("VIN: "), 0u);
    EXPECT_EQ(console.output().find("Record ID: "), string::npos);
}

TEST(MainUiTest, ServiceLogStopsAtRecordIdPromptWhenInputEnds)
{
    ConsoleRedirect console("VIN-EOF\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EOF", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    EXPECT_NE(console.output().find("Record ID: "), string::npos);
    EXPECT_EQ(console.output().find("Service type"), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogStopsAtServiceTypePromptWhenInputEnds)
{
    ConsoleRedirect console("VIN-EOF\nMR-EOF\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EOF", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    EXPECT_NE(console.output().find("Service type"), string::npos);
    EXPECT_EQ(console.output().find("Service date"), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogStopsAtDatePromptWhenInputEnds)
{
    ConsoleRedirect console("VIN-EOF\nMR-EOF\nOil and Filter Change\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EOF", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    EXPECT_NE(console.output().find("Service date"), string::npos);
    EXPECT_EQ(console.output().find("Mileage at service"), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogStopsAtMileagePromptWhenInputEnds)
{
    ConsoleRedirect console(
        "VIN-EOF\nMR-EOF\nOil and Filter Change\n2020-01-01\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EOF", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    EXPECT_NE(console.output().find("Mileage at service"), string::npos);
    EXPECT_EQ(console.output().find("Cost in cents"), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogStopsAtCostPromptWhenInputEnds)
{
    ConsoleRedirect console(
        "VIN-EOF\nMR-EOF\nOil and Filter Change\n2020-01-01\n1000\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EOF", "Toyota", "Camry", 2021, 1000));

    logService(fleet);

    EXPECT_NE(console.output().find("Cost in cents: "), string::npos);
    EXPECT_EQ(console.output().find("Service record saved."), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogRetriesWhitespaceOnlyRecordId)
{
    ConsoleRedirect console(
        "VIN-BLANK-ID\n \t\nMR-VALID\nOil and Filter Change\n"
        "2020-01-01\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-BLANK-ID", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-BLANK-ID");
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getRecordId(), "MR-VALID");
    EXPECT_NE(console.output().find("Record ID must not be blank."), string::npos);
}

TEST(MainUiTest, ServiceLogRetriesDuplicateRecordIdForSameVehicle)
{
    ConsoleRedirect console(
        "VIN-DUPLICATE-ID\nMR-DUPLICATE\nMR-NEW\n"
        "Oil and Filter Change\n2020-01-02\n1000\n50\n");
    FleetManager fleet;
    auto vehicle = make_unique<Sedan>(
        "VIN-DUPLICATE-ID", "Toyota", "Camry", 2021, 1000);
    vehicle->logServiceEvent(
        MaintenanceRecord("MR-DUPLICATE", "Oil and Filter Change",
                          "2020-01-01", 1000, 25));
    fleet.addVehicle(move(vehicle));

    logService(fleet);

    const Vehicle* loggedVehicle = fleet.findVehicle("VIN-DUPLICATE-ID");
    ASSERT_EQ(loggedVehicle->getMaintenanceHistory().size(), 2u);
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getRecordId(),
              "MR-DUPLICATE");
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[1].getRecordId(), "MR-NEW");
    EXPECT_NE(console.output().find(
                  "A service record with this ID already exists for this vehicle."),
              string::npos);
}

TEST(MainUiTest, ServiceLogFindsDuplicateRecordIdBeyondFirstHistoryEntry)
{
    ConsoleRedirect console(
        "VIN-HISTORY-IDS\nMR-SECOND\nMR-THIRD\n"
        "Oil and Filter Change\n2020-01-03\n1000\n0\n");
    FleetManager fleet;
    auto vehicle = make_unique<Sedan>(
        "VIN-HISTORY-IDS", "Toyota", "Camry", 2021, 1000);
    vehicle->logServiceEvent(
        MaintenanceRecord("MR-FIRST", "Legacy service", "2020-01-01", 0, 0));
    vehicle->logServiceEvent(
        MaintenanceRecord("MR-SECOND", "Legacy service", "2020-01-02", 0, 0));
    fleet.addVehicle(move(vehicle));

    logService(fleet);

    const Vehicle* loggedVehicle = fleet.findVehicle("VIN-HISTORY-IDS");
    ASSERT_EQ(loggedVehicle->getMaintenanceHistory().size(), 3u);
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getRecordId(), "MR-FIRST");
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[1].getRecordId(), "MR-SECOND");
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[2].getRecordId(), "MR-THIRD");
    EXPECT_NE(console.output().find(
                  "A service record with this ID already exists for this vehicle."),
              string::npos);
}

TEST(MainUiTest, ServiceLogAllowsSameRecordIdForDifferentVehicles)
{
    ConsoleRedirect console(
        "VIN-SECOND\nMR-SHARED\nOil and Filter Change\n2020-01-02\n0\n0\n");
    FleetManager fleet;
    auto firstVehicle = make_unique<Sedan>(
        "VIN-FIRST", "Toyota", "Camry", 2021, 0);
    firstVehicle->logServiceEvent(
        MaintenanceRecord("MR-SHARED", "Oil and Filter Change",
                          "2020-01-01", 0, 0));
    fleet.addVehicle(move(firstVehicle));
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-SECOND", "Honda", "Civic", 2022, 0));

    logService(fleet);

    ASSERT_EQ(fleet.findVehicle("VIN-FIRST")->getMaintenanceHistory().size(), 1u);
    ASSERT_EQ(fleet.findVehicle("VIN-SECOND")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-SECOND")
                  ->getMaintenanceHistory()[0].getRecordId(),
              "MR-SHARED");
    EXPECT_EQ(console.output().find(
                  "A service record with this ID already exists for this vehicle."),
              string::npos);
}

TEST(MainUiTest, ServiceLogRetriesWhitespaceOnlyServiceType)
{
    ConsoleRedirect console(
        "VIN-BLANK-TYPE\nMR-TYPE\n \t \nOil and Filter Change\n"
        "2020-01-01\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-BLANK-TYPE", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-BLANK-TYPE");
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceType(),
              "Oil and Filter Change");
    EXPECT_NE(console.output().find("Service type must not be blank."), string::npos);
}

TEST(MainUiTest, ServiceLogRequiresAnExactVinMatch)
{
    ConsoleRedirect console(
        " VIN-EXACT\nVIN-EXACT\nMR-EXACT\nOil and Filter Change\n"
        "2020-01-01\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EXACT", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    EXPECT_NE(console.output().find("No vehicle is registered with that VIN."),
              string::npos);
    ASSERT_EQ(fleet.findVehicle("VIN-EXACT")->getMaintenanceHistory().size(), 1u);
}

TEST(MainUiTest, ServiceLogRejectsUnscheduledServiceType)
{
    ConsoleRedirect console(
        "VIN-UNSCHEDULED\nMR-UNSCHEDULED\nOne-off repair\n"
        "Oil and Filter Change\n"
        "2020-01-01\n1000\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-UNSCHEDULED", "Toyota", "Camry", 2021, 1000));
    const size_t scheduleCount =
        fleet.findVehicle("VIN-UNSCHEDULED")->getMaintenanceSchedules().size();

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-UNSCHEDULED");
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceSchedules().size(), scheduleCount);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceType(),
              "Oil and Filter Change");
    const string output = console.output();
    EXPECT_NE(output.find("Oil and Filter Change"), string::npos);
    EXPECT_NE(output.find("Tire Rotation"), string::npos);
    EXPECT_NE(output.find(
                  "Service type must match one of this vehicle's maintenance schedule names."),
              string::npos);
}

template <typename VehicleType>
void expectEveryScheduleNameCanBeLogged(const string& vin)
{
    const vector<string> serviceTypes = {
        "Oil and Filter Change",
        "Tire Rotation",
        "Brake Inspection",
        "Tire Replacement",
        "Coolant Service",
        "Engine Air Filter Replacement"
    };
    const string today = fleet_detail::todayUtc();
    string input;
    for (size_t i = 0; i < serviceTypes.size(); ++i) {
        input += vin + "\nMR-" + to_string(i) + "\n" + serviceTypes[i]
            + "\n" + today + "\n0\n0\n";
    }

    ConsoleRedirect console(input);
    FleetManager fleet;
    fleet.addVehicle(make_unique<VehicleType>(
        vin, "Test", "Model", 2021, 0));

    for (size_t i = 0; i < serviceTypes.size(); ++i) {
        logService(fleet);
    }

    const Vehicle* vehicle = fleet.findVehicle(vin);
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), serviceTypes.size());
    for (size_t i = 0; i < serviceTypes.size(); ++i) {
        EXPECT_EQ(vehicle->getMaintenanceHistory()[i].getServiceType(),
                  serviceTypes[i]);
    }
}

TEST(MainUiTest, ServiceLogAcceptsEverySedanScheduleName)
{
    expectEveryScheduleNameCanBeLogged<Sedan>("VIN-SEDAN-SCHEDULES");
}

TEST(MainUiTest, ServiceLogAcceptsEveryTruckScheduleName)
{
    expectEveryScheduleNameCanBeLogged<Truck>("VIN-TRUCK-SCHEDULES");
}

TEST(MainUiTest, ServiceLogAcceptsEveryVanScheduleName)
{
    expectEveryScheduleNameCanBeLogged<Van>("VIN-VAN-SCHEDULES");
}

TEST(MainUiTest, ServiceLogRejectsCaseAndWhitespaceVariantsOfScheduleNames)
{
    ConsoleRedirect console(
        "VIN-STRICT-TYPE\nMR-STRICT\n"
        "oil and Filter Change\nOil and Filter Change \n"
        "Oil and Filter Change\n2020-01-01\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-STRICT-TYPE", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-STRICT-TYPE");
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceType(),
              "Oil and Filter Change");
    const string output = console.output();
    const string error =
        "Service type must match one of this vehicle's maintenance schedule names.";
    EXPECT_NE(output.find(error), string::npos);
    EXPECT_NE(output.find(error), output.rfind(error));
}

TEST(MainUiTest, ServiceLogOnlyAcceptsSchedulesFromSelectedVehicle)
{
    ConsoleRedirect console(
        "VIN-LOCAL-SCHEDULE\nMR-LOCAL\nOther Vehicle Only\nLocal Service\n"
        "2020-01-01\n0\n0\n");
    FleetManager fleet;
    auto selectedVehicle = make_unique<Sedan>(
        "VIN-LOCAL-SCHEDULE", "Toyota", "Camry", 2021, 0);
    selectedVehicle->addMaintenanceSchedule(
        MaintenanceSchedule("Local Service", 100, 0));
    auto otherVehicle = make_unique<Truck>(
        "VIN-OTHER-SCHEDULE", "Ford", "F-150", 2021, 0);
    otherVehicle->addMaintenanceSchedule(
        MaintenanceSchedule("Other Vehicle Only", 100, 0, 365, "2025-01-01"));
    fleet.addVehicle(move(selectedVehicle));
    fleet.addVehicle(move(otherVehicle));

    logService(fleet);

    const Vehicle* vehicle = fleet.findVehicle("VIN-LOCAL-SCHEDULE");
    ASSERT_EQ(vehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(vehicle->getMaintenanceHistory()[0].getServiceType(), "Local Service");
    EXPECT_NE(console.output().find("Local Service"), string::npos);
    EXPECT_EQ(console.output().find("Other Vehicle Only"), string::npos);
    EXPECT_NE(console.output().find(
                  "Service type must match one of this vehicle's maintenance schedule names."),
              string::npos);
}

TEST(MainUiTest, ServiceLogStopsAtServiceTypePromptAfterInvalidChoiceAndEof)
{
    ConsoleRedirect console(
        "VIN-INVALID-EOF\nMR-INVALID-EOF\nNot a schedule\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-INVALID-EOF", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    const string output = console.output();
    EXPECT_NE(output.find(
                  "Service type must match one of this vehicle's maintenance schedule names."),
              string::npos);
    EXPECT_EQ(output.find("Service date"), string::npos);
    EXPECT_TRUE(fleet.findVehicle("VIN-INVALID-EOF")->getMaintenanceHistory().empty());
}

TEST(MainUiTest, ServiceLogAcceptsEarliestValidServiceDate)
{
    ConsoleRedirect console(
        "VIN-EARLIEST\nMR-EARLIEST\nOil and Filter Change\n0001-01-01\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-EARLIEST", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    ASSERT_EQ(fleet.findVehicle("VIN-EARLIEST")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-EARLIEST")
                  ->getMaintenanceHistory()[0].getServiceDate(),
              "0001-01-01");
}

TEST(MainUiTest, ServiceLogRejectsNonLeapCenturyDateAndAcceptsLeapDay)
{
    ConsoleRedirect console(
        "VIN-LEAP\nMR-LEAP\nOil and Filter Change\n"
        "1900-02-29\n2000-02-29\n0\n0\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-LEAP", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    ASSERT_EQ(fleet.findVehicle("VIN-LEAP")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-LEAP")
                  ->getMaintenanceHistory()[0].getServiceDate(),
              "2000-02-29");
    EXPECT_NE(console.output().find("Service date must be a valid date"),
              string::npos);
}

TEST(MainUiTest, ServiceLogAcceptsMileageAndDateAtScheduleLowerBounds)
{
    ConsoleRedirect console(
        "VIN-SCHEDULE-BOUND\nMR-SCHEDULE-BOUND\nAnnual Inspection\n"
        "2025-01-01\n5000\n0\n");
    FleetManager fleet;
    auto vehicle = make_unique<Sedan>(
        "VIN-SCHEDULE-BOUND", "Toyota", "Camry", 2021, 10000);
    vehicle->addMaintenanceSchedule(
        MaintenanceSchedule("Annual Inspection", 10000, 5000, 365, "2025-01-01"));
    fleet.addVehicle(move(vehicle));

    logService(fleet);

    const Vehicle* loggedVehicle = fleet.findVehicle("VIN-SCHEDULE-BOUND");
    ASSERT_EQ(loggedVehicle->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getMileageAtService(), 5000);
    EXPECT_EQ(loggedVehicle->getMaintenanceHistory()[0].getServiceDate(), "2025-01-01");
}

TEST(MainUiTest, ServiceLogRetriesMileageOverflowThenAcceptsIntMaximum)
{
    const string input = "VIN-MAX-MILEAGE\nMR-MAX-MILEAGE\nOil and Filter Change\n"
        "2020-01-01\n2147483648\n2147483647\n0\n";
    ConsoleRedirect console(input);
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-MAX-MILEAGE", "Toyota", "Camry", 2021,
        numeric_limits<int>::max()));

    logService(fleet);

    ASSERT_EQ(fleet.findVehicle("VIN-MAX-MILEAGE")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-MAX-MILEAGE")
                  ->getMaintenanceHistory()[0].getMileageAtService(),
              numeric_limits<int>::max());
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
}

TEST(MainUiTest, ServiceLogRetriesCostOverflowThenAcceptsInt64Maximum)
{
    ConsoleRedirect console(
        "VIN-MAX-COST\nMR-MAX-COST\nOil and Filter Change\n2020-01-01\n0\n"
        "-1\n9223372036854775808\n9223372036854775807\n");
    FleetManager fleet;
    fleet.addVehicle(make_unique<Sedan>(
        "VIN-MAX-COST", "Toyota", "Camry", 2021, 0));

    logService(fleet);

    ASSERT_EQ(fleet.findVehicle("VIN-MAX-COST")->getMaintenanceHistory().size(), 1u);
    EXPECT_EQ(fleet.findVehicle("VIN-MAX-COST")
                  ->getMaintenanceHistory()[0].getCostCents(),
              numeric_limits<int64_t>::max());
    EXPECT_NE(console.output().find("Service cost in cents must not be negative."),
              string::npos);
    EXPECT_NE(console.output().find("Please enter a whole number of cents."),
              string::npos);
}

TEST(MainUiTest, RegistrationDoesNotAddVehicleWhenInputEndsAtOptionalPlate)
{
    ConsoleRedirect console(
        "1\nVIN-NO-PLATE\nHonda\nCivic\n2024\n0\n");
    FleetManager fleet;

    EXPECT_FALSE(registerVehicle(fleet));
    EXPECT_TRUE(fleet.listVehicles().empty());
    EXPECT_EQ(console.output().find("Vehicle registered."), string::npos);
}

TEST(MainUiTest, RegistrationRetriesWhitespaceOnlyMake)
{
    ConsoleRedirect console(
        "1\nVIN-MAKE\n \t \nToyota\nCamry\n2024\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-MAKE")->getMake(), "Toyota");
    EXPECT_NE(console.output().find("Make must not be blank."), string::npos);
}

TEST(MainUiTest, RegistrationRetriesWhitespaceOnlyModel)
{
    ConsoleRedirect console(
        "1\nVIN-MODEL\nToyota\n \t \nCamry\n2024\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-MODEL")->getModel(), "Camry");
    EXPECT_NE(console.output().find("Model must not be blank."), string::npos);
}

TEST(MainUiTest, RegistrationRejectsYearAboveIntRangeThenAcceptsZero)
{
    ConsoleRedirect console(
        "1\nVIN-YEAR-ZERO\nToyota\nCamry\n2147483648\n0\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-YEAR-ZERO")->getYear(), 0);
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
}

TEST(MainUiTest, RegistrationAcceptsMaximumIntYear)
{
    ConsoleRedirect console(
        "1\nVIN-YEAR-MAX\nToyota\nCamry\n"
        + to_string(numeric_limits<int>::max()) + "\n0\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-YEAR-MAX")->getYear(),
              numeric_limits<int>::max());
}

TEST(MainUiTest, RegistrationRejectsMileageAboveIntRangeThenAcceptsZero)
{
    ConsoleRedirect console(
        "1\nVIN-MILEAGE-ZERO\nToyota\nCamry\n2024\n2147483648\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-MILEAGE-ZERO")->getMileage(), 0);
    EXPECT_NE(console.output().find("Please enter a whole number."), string::npos);
}

TEST(MainUiTest, RegistrationAcceptsMaximumIntMileage)
{
    ConsoleRedirect console(
        "1\nVIN-MILEAGE-MAX\nToyota\nCamry\n2024\n"
        + to_string(numeric_limits<int>::max()) + "\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-MILEAGE-MAX")->getMileage(),
              numeric_limits<int>::max());
}

TEST(MainUiTest, RegistrationRejectsMinimumIntMileageThenAcceptsZero)
{
    ConsoleRedirect console(
        "1\nVIN-MILEAGE-MIN\nToyota\nCamry\n2024\n-2147483648\n0\n\n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-MILEAGE-MIN")->getMileage(), 0);
    EXPECT_NE(console.output().find("Initial mileage must not be negative."),
              string::npos);
}

TEST(MainUiTest, RegistrationPreservesWhitespaceInOptionalLicensePlate)
{
    ConsoleRedirect console(
        "1\nVIN-PLATE\nToyota\nCamry\n2024\n0\n  PLATE-42  \n");
    FleetManager fleet;

    ASSERT_TRUE(registerVehicle(fleet));

    EXPECT_EQ(fleet.findVehicle("VIN-PLATE")->getLicensePlate(),
              "  PLATE-42  ");
}

TEST(MainUiTest, RegistersListsAndExits)
{
    ConsoleRedirect console(
        "2\n1\nVIN-001\nToyota\nCamry\n2021\n10000\nPLATE-1\n"
        "1\n8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("Vehicle registered."), string::npos);
    EXPECT_NE(output.find("Sedan | 2021 Toyota Camry | VIN: VIN-001"),
              string::npos);
    EXPECT_NE(output.find("Exiting."), string::npos);
}

TEST(MainUiTest, ReportsInvalidMenuChoiceAndUnknownVehicle)
{
    ConsoleRedirect console(
        "0\n3\nMISSING-VIN\n4\nMISSING-VIN\n7\nMISSING-VIN\n8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("Choose an option from 1 through 8."), string::npos);
    EXPECT_NE(output.find("No vehicle is registered with that VIN."),
              string::npos);
    EXPECT_EQ(output.find("Vehicle removed."), string::npos);
    EXPECT_NE(output.find("Exiting."), string::npos);
}

TEST(MainUiTest, ListsVehiclesThatNeedService)
{
    ConsoleRedirect console(
        "2\n1\nVIN-DUE\nToyota\nCamry\n2021\n10000\n\n"
        "4\nVIN-DUE\n1\n15000\n"
        "6\n8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("Mileage updated."), string::npos);
    EXPECT_NE(output.find("Sedan | 2021 Toyota Camry | VIN: VIN-DUE"),
              string::npos);
    EXPECT_NE(output.find("SERVICE DUE"), string::npos);
}

TEST(MainUiTest, ReportsDuplicateVinAndInvalidServiceDate)
{
    ConsoleRedirect console(
        "2\n1\nVIN-DUP\nToyota\nCamry\n2021\n10000\n\n"
        "2\n2\nVIN-DUP\nVIN-OTHER\nFord\nF-150\n2022\n20000\n\n"
        "5\nVIN-DUP\nMR-INVALID\nOil and Filter Change\n2025-02-30\n"
        "10000\n5000\n"
        "8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("A vehicle with this VIN is already registered."),
              string::npos);
    EXPECT_NE(output.find("Service date must be a valid date in YYYY-MM-DD format."),
              string::npos);
    EXPECT_EQ(output.find("Service record saved."), string::npos);
}

TEST(MainUiTest, UpdatesLogsViewsAndRemovesVehicle)
{
    const string today = fleet_detail::todayUtc();
    ConsoleRedirect console(
        "2\n1\nVIN-002\nHonda\nAccord\n2022\n15000\nPLATE-2\n"
        "4\nVIN-002\n1\n16000\n"
        "4\nVIN-002\n2\n2\n"
        "5\nVIN-002\nMR-002\nOil and Filter Change\n" + today + "\n"
        "16000\n12550\n"
        "3\nVIN-002\n"
        "7\nVIN-002\n"
        "1\n"
        "8\n");

    EXPECT_EQ(vehicle_fleet_application_main(), 0);

    const string output = console.output();
    EXPECT_NE(output.find("Mileage updated."), string::npos);
    EXPECT_NE(output.find("Status updated."), string::npos);
    EXPECT_NE(output.find("Service record saved."), string::npos);
    EXPECT_NE(output.find("16000 miles | $125.50"), string::npos);
    EXPECT_NE(output.find("Vehicle removed."), string::npos);
    EXPECT_NE(output.find("No vehicles are registered."), string::npos);
    EXPECT_EQ(output.find("Operation failed:"), string::npos);
}
