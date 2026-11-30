#include "Checker.h"

#include <iostream>
#include <limits>
#include <sstream>

using namespace std;

// Checker for a successful string input, returns false when input ends (i.e. EOF)
bool readLine(const string& prompt, string& value)
{
    cout << prompt;
    return static_cast<bool>(getline(cin, value));
}

// Checker for empty strings (i.e. "", "    ", "\t\r\n")
// In other words, rejects strings containing at least one non-whitespace character
bool isBlank(const string& value)
{
    return value.find_first_not_of(" \t\n\r\f\v") == string::npos;
}

// Checker for valid integers
// Repeatedly asks for input until input is valid (only accepts whole numbers)
bool readInteger(const string& prompt, int& value)
{
    while (true) {
        string input;
        if (!readLine(prompt, input)) {
            return false;
        }

        // istringstream used for parsing ints
        istringstream parser(input);
        long long parsed = 0;
        char extra = '\0';
        // Checks for extra characters (non-ints)
        if (parser >> parsed && !(parser >> extra)
            && parsed >= numeric_limits<int>::min()
            && parsed <= numeric_limits<int>::max()) {
            value = static_cast<int>(parsed);
            return true;
        }
        cout << "Please enter a whole number.\n";
    }
}

// Checker for ints (in cents), similar process to readInteger
bool readInt64(const string& prompt, int64_t& value)
{
    while (true) {
        string input;
        if (!readLine(prompt, input)) {
            return false;
        }

        istringstream parser(input);
        long long parsed = 0;
        char extra = '\0';
        if (parser >> parsed && !(parser >> extra)) {
            value = static_cast<int64_t>(parsed);
            return true;
        }
        cout << "Please enter a whole number of cents.\n";
    }
}

// Displays the three valud vehicle status choices
// Calls readInteger() to read the user's choice
bool readStatus(VehicleStatus& status)
{
    int choice = 0;
    while (true) {
        cout << "1. Available\n2. In service\n3. Out of service\n";
        if (!readInteger("Status: ", choice)) {
            return false;
        }
        // Converts a valid choice to a vehicle status
        if (choice >= 1 && choice <= 3) {
            status = choice == 1 ? VehicleStatus::AVAILABLE
                : choice == 2 ? VehicleStatus::IN_SERVICE
                : VehicleStatus::OUT_OF_SERVICE;
            return true;
        }
        cout << "Choose 1, 2, or 3.\n";
    }
}
