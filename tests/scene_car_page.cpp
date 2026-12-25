// prints "model=image," for a lit scene of the real page plan (the plan.cfg of the build), for tools/preview.py:
//   scene_car_page [doors|blank] -> sample readings (doors open); blank: the no-data page
#define PLATFORM_SPORT_PAGE_LAUNCH_HPP
namespace sport_page { static inline int launch(const char*) { return 0; } static inline bool alive(int) { return false; } }
#define CAR_F10_PLAN_PATH "build/car-f10/page/payload/plan.cfg"   // run from the repository folder
#include "apps/car-f10/page/car.hpp"
#include <stdio.h>
#include <string.h>

using namespace sport_page;
static SportData none;

int main(int argc, char** argv) {
    Car car;
    unsigned ids[max_images];
    if (argc > 1 && !strcmp(argv[1], "blank")) {   // what the page shows with no data (the description must install the same)
        car.blank(ids);
        for (unsigned i = 0; i < car.count(); ++i) printf("%u=%u,", 200 + i, ids[i]);
        return 0;
    }
    car.enter();
    car.deliver(1, "{\"temperatureInterior\":21.5}", 2000);
    car.deliver(3, "{\"headlights\":1}", 2000);
    car.deliver(4, "{\"acceleration\":{\"lateral\":6.9,\"longitudinal\":-8.8}}", 1900);
    car.deliver(4, "{\"acceleration\":{\"lateral\":3.43,\"longitudinal\":-5.9}}", 2000);
    car.tire(0, 24, 2000); car.tire(1, 24, 2000); car.tire(2, 19, 2000); car.tire(3, 24, 2000);
    for (unsigned i = 0; i < 4; ++i) car.tire_temperature(i, 7 + i, 2000);
    car.deliver(0, "{\"temperature\":{\"engine\":90,\"oil\":98}}", 2000);
    car.deliver(2, "{\"battery\":70}", 2000);
    car.gearbox(48, 2000);
    car.gear(6, 2000);
    car.km(123, 2000);
    car.boost_mbar(2400, 1000, 2000);
    car.speed(112, 2000);
    car.oil_pressure_mbar(3200, 2000);
    car.rpm(3500, 2000);
    car.torque(390, 2000);
    for (unsigned at = 4000; at <= 22000; at += 2000) car.rpm(3500, at);
    if (argc > 1 && !strcmp(argv[1], "park")) {
        car.gear_symbol('P', 22100);
        car.deliver(5, "{\"doors\":{\"driver\":1,\"passenger\":0,\"driverRear\":0,\"passengerRear\":0}}", 22100);
    } else if (argc > 1) {
        car.deliver(5, "{\"doors\":{\"driver\":1,\"passenger\":0,\"driverRear\":0,\"passengerRear\":1}}", 2000);
    }
    car.select(none, ids);
    for (unsigned i = 0; i < car.count(); ++i) printf("%u=%u,", 200 + i, ids[i]);
    return 0;
}

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(".", "libCarF10.so", "w", "d", "l", "p", "r", "CAR");
