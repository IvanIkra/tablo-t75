// The way back to the normal firmware, kept in the other OTA slot (DEMO.md).
#pragma once
#include <stddef.h>

namespace rollback {

// The version of the firmware in the other slot, "fw-0.12"; false with the reason when
// there is nothing to go back to.
bool previous(char *version, size_t n, const char **why);
// Boot from the other slot after the next restart. The image is checked first; nullptr
// when done, else why not.
const char *select();
// Keep this demo: without it the bootloader goes back to the previous firmware on the
// next restart after an update.
void confirm();
// True when the bootloader started this boot on trial, so confirm() had something to
// confirm: the first start after an update, with the bootloader's rollback working.
bool wasOnTrial();

}  // namespace rollback
