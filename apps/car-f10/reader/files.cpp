// SPDX-License-Identifier: GPL-3.0-only
// the RAM files the car page's DPF reader shares with its page; the lock is the one every reader takes
#include "apps/car-f10/ram_files.h"
#include "apps/car-f10/reader/sport-reader.h"

const sport::Files sport::files = {RAM3_CAR_F10_LOCK, RAM3_CAR_F10_WANT, RAM3_CAR_F10_DID, RAM3_CAR_F10_DID ".new"};
