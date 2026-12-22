// SPDX-License-Identifier: GPL-3.0-only
// the car plugin: the Sport page with the drive and engine screens and its files
#define DPF_F10_DIDS_PATH "/var/opt/hmi/data/rw/Plugins/CarF10/dpf-dids.cfg"
#include "apps/car-f10/page/car.hpp"
#include "apps/car-f10/ram_files.h"
#include "platform/sport-page/sport-page.hpp"

#define CAR_F10_HOME "/var/opt/hmi/data/rw/Plugins/CarF10"

const sport_page::Files sport_page::files = SPORT_PAGE_FILES(CAR_F10_HOME, "libCarF10.so", RAM3_CAR_F10_WANT,
    RAM3_CAR_F10_DID, RAM3_CAR_F10_LOADED, RAM3_CAR_F10_PAGE_LOG, RAM3_CAR_F10_READER_LOG, "CAR_F10");

extern "C" {
__attribute__((visibility("default"))) sport_page::Descriptor pluginAppInfo =
    {1, 1, "CarF10", "NBT-Project", sport_page::create<sport_page::Car>, sport_page::destroy};
}
