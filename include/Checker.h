#ifndef CHECKER_H
#define CHECKER_H

#include "Vehicle.h"

#include <cstdint>
#include <string>

// Reads a complete line of input. Returns false when input ends.
bool readLine(const std::string& prompt, std::string& value);

// Returns true when a string contains only whitespace or is empty.
bool isBlank(const std::string& value);

// Reads a whole number within the range of an int.
bool readInteger(const std::string& prompt, int& value);

// Reads a whole number for values such as costs stored in cents.
bool readInt64(const std::string& prompt, std::int64_t& value);

// Reads and validates one of the available vehicle status choices.
bool readStatus(VehicleStatus& status);

#endif // CHECKER_H
