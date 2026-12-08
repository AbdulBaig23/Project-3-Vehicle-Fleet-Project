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
