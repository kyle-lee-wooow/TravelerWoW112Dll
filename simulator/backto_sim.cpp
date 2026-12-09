#include <cassert>
#include <cmath>
#include <iostream>
#include <sstream>
#include <string>

// Standalone geometry model using synthetic positions, measured in model units.
class MotionModel {
public:
    double x = 0, y = 0, facing = 0;
    bool moving = false;

    bool backto(double targetX, double targetY, double heading) {
        if (!std::isfinite(targetX) || !std::isfinite(targetY) ||
            !std::isfinite(heading) || heading < 0 || heading >= 2 * pi)
            return false;
        const double dx = targetX - x;
        const double dy = targetY - y;
        const double length = std::hypot(dx, dy);
        if (!std::isfinite(length)) return false;
        if (length > 0 &&
            std::hypot(dx / length + std::cos(heading),
                       dy / length + std::sin(heading)) > 1e-6)
            return false;
        destinationX = targetX;
        destinationY = targetY;
        facing = heading;
        moving = length > 0;
        return true;
    }

    bool backto(double targetX, double targetY) {
        return backto(targetX, targetY, facing);
    }

    void stop() { moving = false; }
    void manualInput() { stop(); }

    void advance(double distance) {
        if (!moving || !std::isfinite(distance) || distance <= 0) return;
        const double dx = destinationX - x;
        const double dy = destinationY - y;
        const double remaining = std::hypot(dx, dy);
        if (distance >= remaining) {
            x = destinationX;
            y = destinationY;
            stop();
            return;
        }
        x += distance * dx / remaining;
        y += distance * dy / remaining;
    }

private:
    static constexpr double pi = 3.14159265358979323846;
    double destinationX = 0, destinationY = 0;
};

// Statistics for synthetic outcomes supplied by a test.
struct LootSummary {
    unsigned succeeded = 0;
    unsigned outOfRange = 0;
    unsigned inventoryFull = 0;
    unsigned disappeared = 0;
    unsigned unknown = 0;

    std::string json() const {
        const auto failed = outOfRange + inventoryFull + disappeared + unknown;
        std::ostringstream output;
        output << "{\"processed\":" << succeeded + failed
               << ",\"succeeded\":" << succeeded
               << ",\"failed\":" << failed
               << ",\"reasons\":{\"out_of_range\":" << outOfRange
               << ",\"inventory_full\":" << inventoryFull
               << ",\"disappeared\":" << disappeared
               << ",\"unknown\":" << unknown << "}}";
        return output.str();
    }
};

int main() {
    MotionModel model;
    assert(!model.backto(5, 0, 0));
    assert(!model.backto(-5, 0, -1));
    assert(model.backto(-5, 0));
    model.advance(2);
    assert(model.x == -2 && model.facing == 0 && model.moving);
    assert(model.backto(-5, 0, 0));
    model.advance(1);
    assert(model.x == -3 && model.moving);
    model.manualInput();
    model.advance(1);
    assert(model.x == -3 && !model.moving);
    assert(model.backto(-5, 0));
    model.advance(10);
    assert(model.x == -5 && !model.moving);
    assert(model.backto(-5, 0) && !model.moving);
    LootSummary summary;
    summary.succeeded = 2;
    summary.inventoryFull = 1;
    assert(summary.json() == "{\"processed\":3,\"succeeded\":2,\"failed\":1,\"reasons\":{\"out_of_range\":0,\"inventory_full\":1,\"disappeared\":0,\"unknown\":0}}");
    std::cout << summary.json() << '\n';
    std::cout << "Simulation checks passed\n";
}
