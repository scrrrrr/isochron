// isochron – the USB device names
// Copyright (C) 2026 alh (alh@rawmedium.org) – GPLv3, see LICENSE
//
// The names the computer shows for the module (browser port list, System Information,
// Device Manager). The Teensy core takes these in place of its own ("USB Serial",
// "Teensyduino"). The USB IDs stay PJRC's, so the program button and Teensy Loader
// work as before.
#ifdef __arm__
#include "usb_names.h"

extern "C" {
struct usb_string_descriptor_struct usb_string_product_name = {
    2 + 8 * 2, 3, {'i', 's', 'o', 'c', 'h', 'r', 'o', 'n'}};
struct usb_string_descriptor_struct usb_string_manufacturer_name = {
    2 + 8 * 2, 3, {'i', 's', 'o', 'c', 'h', 'r', 'o', 'n'}};
}
#endif
