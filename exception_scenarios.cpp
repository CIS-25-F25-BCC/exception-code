// exception_scenarios.cpp - Demonstrate unexpected exception behaviors
// Build: g++ -std=c++11 exception_scenarios.cpp -o exception_scenarios
// Usage: ./exception_scenarios --scenario <number>

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>
#include <cstdlib>

// ============================================================================
// Scenario 1: Throwing from Destructors
// ============================================================================

class BadResource {
    int* data;
public:
    BadResource() {
        data = new int[100];
        std::cout << "BadResource constructed\n";
    }

    ~BadResource() {
        std::cout << "BadResource destructor called\n";
        delete[] data;
        throw std::runtime_error("Destructor threw!");  // DANGER!
    }
};

void scenario1() {
    std::cout << "\n=== Scenario 1: Throwing from Destructor ===\n";
    std::cout << "What happens when a destructor throws during stack unwinding?\n\n";

    try {
        BadResource r;
        std::cout << "About to throw 'First exception' from try block\n";
        throw std::runtime_error("First exception");
    } catch (const std::exception& e) {
        std::cout << "Caught: " << e.what() << "\n";
    }

    std::cout << "\n⚠️  Program will call std::terminate() and crash!\n";
    std::cout << "C++ cannot handle two active exceptions at once.\n";
    // Program terminates before reaching here
}

// ============================================================================
// Scenario 2: Exception in Catch Block
// ============================================================================

void scenario2() {
    std::cout << "\n=== Scenario 2: Exception in Catch Block ===\n";
    std::cout << "What happens when a catch block throws a new exception?\n\n";

    try {
        try {
            std::cout << "Throwing 'Original error'\n";
            throw std::runtime_error("Original error");
        } catch (const std::exception& e) {
            std::cout << "Caught: " << e.what() << "\n";
            std::cout << "Now throwing 'Error in error handler!' from catch block\n";
            throw std::logic_error("Error in error handler!");
        }
    } catch (const std::exception& e) {
        std::cout << "\nOuter catch received: " << e.what() << "\n";
        std::cout << "Result: The new exception replaces the original one.\n";
        std::cout << "Lesson: Keep catch blocks simple and exception-safe.\n";
    }
}

// ============================================================================
// Scenario 3: Custom Exception Types
// ============================================================================

struct FileError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct NetworkError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

struct ValidationError : std::exception {
    std::string filename;
    int line_number;
    std::string problem;
    mutable std::string message;

    ValidationError(std::string file, int line, std::string msg)
        : filename(file), line_number(line), problem(msg) {}

    const char* what() const noexcept override {
        message = filename + ":" + std::to_string(line_number) + ": " + problem;
        return message.c_str();
    }
};

void processData() {
    throw FileError("Could not open config.txt");
}

void scenario3() {
    std::cout << "\n=== Scenario 3: Custom Exception Types ===\n";
    std::cout << "Using custom exceptions for structured error handling.\n\n";

    try {
        std::cout << "Attempting to process data...\n";
        processData();
    } catch (const FileError& e) {
        std::cout << "\n✗ FILE ERROR: " << e.what() << "\n";
        std::cout << "  → Action: Check your config file exists\n";
        std::cout << "  → Exit code: 2\n";
    } catch (const NetworkError& e) {
        std::cout << "\n✗ NETWORK ERROR: " << e.what() << "\n";
        std::cout << "  → Action: Check your internet connection\n";
        std::cout << "  → Exit code: 3\n";
    } catch (const std::exception& e) {
        std::cout << "\n✗ UNKNOWN ERROR: " << e.what() << "\n";
        std::cout << "  → Exit code: 1\n";
    }

    std::cout << "\nExample of ValidationError with context:\n";
    try {
        throw ValidationError("data.csv", 42, "Missing required field");
    } catch (const ValidationError& e) {
        std::cout << "  " << e.what() << "\n";
    }
}

// ============================================================================
// Scenario 4: Exception Safety Violation (Partial Update)
// ============================================================================

class DataStore {
    std::vector<int> primary;
    std::vector<int> backup;
    bool use_safe_version;

public:
    DataStore(bool safe) : use_safe_version(safe) {
        primary = {1, 2, 3};
        backup = {1, 2, 3};
    }

    void updateBoth_unsafe(int value) {
        std::cout << "  Before: primary.size()=" << primary.size()
                  << ", backup.size()=" << backup.size() << "\n";

        primary.push_back(value);
        std::cout << "  ✓ primary.push_back(" << value << ") succeeded\n";

        // Simulate allocation failure on backup
        std::cout << "  ✗ backup.push_back(" << value << ") throws!\n";
        throw std::runtime_error("Allocation failed!");
    }

    void updateBoth_safe(int value) {
        std::cout << "  Before: primary.size()=" << primary.size()
                  << ", backup.size()=" << backup.size() << "\n";

        // Build changes in temporaries
        std::vector<int> temp_primary = primary;
        std::vector<int> temp_backup = backup;

        temp_primary.push_back(value);
        std::cout << "  ✓ temp_primary.push_back(" << value << ") succeeded\n";

        // Simulate allocation failure
        std::cout << "  ✗ temp_backup.push_back(" << value << ") throws!\n";
        throw std::runtime_error("Allocation failed!");

        // Never reached, but would commit here:
        // primary = std::move(temp_primary);
        // backup = std::move(temp_backup);
    }

    void display() const {
        std::cout << "  Primary (" << primary.size() << " elements): ";
        for (int v : primary) std::cout << v << " ";
        std::cout << "\n  Backup  (" << backup.size() << " elements): ";
        for (int v : backup) std::cout << v << " ";
        std::cout << "\n";
    }

    bool isSafe() const { return use_safe_version; }
};

void scenario4() {
    std::cout << "\n=== Scenario 4: Exception Safety Violation ===\n";
    std::cout << "Comparing unsafe vs safe update patterns.\n\n";

    // Unsafe version
    std::cout << "UNSAFE VERSION (partial update):\n";
    DataStore unsafe_store(false);
    std::cout << "Initial state:\n";
    unsafe_store.display();

    try {
        std::cout << "\nCalling updateBoth(4):\n";
        unsafe_store.updateBoth_unsafe(4);
    } catch (const std::exception& e) {
        std::cout << "  Exception caught: " << e.what() << "\n";
    }

    std::cout << "\nFinal state (INCONSISTENT!):\n";
    unsafe_store.display();
    std::cout << "⚠️  Problem: primary was modified but backup wasn't!\n";

    // Safe version
    std::cout << "\n\nSAFE VERSION (strong guarantee):\n";
    DataStore safe_store(true);
    std::cout << "Initial state:\n";
    safe_store.display();

    try {
        std::cout << "\nCalling updateBoth(4):\n";
        safe_store.updateBoth_safe(4);
    } catch (const std::exception& e) {
        std::cout << "  Exception caught: " << e.what() << "\n";
    }

    std::cout << "\nFinal state (CONSISTENT!):\n";
    safe_store.display();
    std::cout << "✓ Both unchanged - strong exception guarantee maintained\n";
}

// ============================================================================
// Main
// ============================================================================

void usage() {
    std::cout << "Usage: ./exception_scenarios --scenario <number>\n";
    std::cout << "\nScenarios:\n";
    std::cout << "  1  Throwing from destructor (causes std::terminate!)\n";
    std::cout << "  2  Exception in catch block\n";
    std::cout << "  3  Custom exception types\n";
    std::cout << "  4  Exception safety violation (partial update)\n";
}

int main(int argc, char** argv) {
    if (argc != 3 || std::string(argv[1]) != "--scenario") {
        usage();
        return 1;
    }

    std::string scenario = argv[2];

    if (scenario == "1") {
        scenario1();
        // Note: This will actually terminate the program!
    } else if (scenario == "2") {
        scenario2();
    } else if (scenario == "3") {
        scenario3();
    } else if (scenario == "4") {
        scenario4();
    } else {
        std::cout << "Unknown scenario: " << scenario << "\n\n";
        usage();
        return 1;
    }

    return 0;
}
