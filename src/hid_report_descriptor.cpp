/*
 * Copyright (C) 2026  Dygma Lab S.L.
 *
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, version 3.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program. If not, see <http://www.gnu.org/licenses/>.
 */

/*
 * The purpose of this module is for defining the HID descriptors and functions for
 * getting the USB and BLE HID descriptor versions in hidDefy module
 */

#include "hidDefy.h"
#include "FirmwareVersion.h"

// ── USB descriptor: same reports as BLE but Raw HID uses 63-byte reports ────
//
// USB Full Speed interrupt endpoints are limited to 64 bytes per packet.
// With the 1-byte report ID prepended, the maximum data payload is 63 bytes.
// The BLE Raw HID section (200 bytes) is always the last item appended by
// HID_DEFY_REPORT_DESCRIPTOR, so we can swap it for a 63-byte version.
//
// Both TUD_HID_REPORT_DESC_GENERIC_INOUT_DYGMA(200,...) and (63,...) produce
// the same number of descriptor bytes (REPORT_COUNT value fits in 1 byte for
// both 63 and 200), verified at compile time via static_assert below.

#define USB_RAW_HID_REPORT_SIZE 63  // 63 data bytes + 1 report ID = 64-byte USB packet

static const uint8_t hid_report_descriptor_ansi[] = HID_DEFY_REPORT_DESCRIPTOR( RAW_USAGE_ANSI );
static const uint8_t hid_report_descriptor_iso[] = HID_DEFY_REPORT_DESCRIPTOR( RAW_USAGE_ISO );

// Probe: measures the exact byte-size of the BLE Raw HID tail in the descriptor.
static const uint8_t ble_rawhid_tail_probe_ansi[] = { TUD_HID_REPORT_DESC_GENERIC_INOUT_DYGMA(BLE_OUTPUT_REPORT_LEN_RAW, RAW_USAGE_ANSI, HID_REPORT_ID(REPORT_ID_RAW)) };
static const uint8_t ble_rawhid_tail_probe_iso[] = { TUD_HID_REPORT_DESC_GENERIC_INOUT_DYGMA(BLE_OUTPUT_REPORT_LEN_RAW, RAW_USAGE_ISO, HID_REPORT_ID(REPORT_ID_RAW)) };

// Replacement: 63-byte Raw HID section for USB
static const uint8_t usb_rawhid_tail_ansi[] = { TUD_HID_REPORT_DESC_GENERIC_INOUT_DYGMA(USB_RAW_HID_REPORT_SIZE, RAW_USAGE_ANSI, HID_REPORT_ID(REPORT_ID_RAW)) };
static const uint8_t usb_rawhid_tail_iso[] = { TUD_HID_REPORT_DESC_GENERIC_INOUT_DYGMA(USB_RAW_HID_REPORT_SIZE, RAW_USAGE_ISO, HID_REPORT_ID(REPORT_ID_RAW)) };

// Compile-time guard: the swap requires both sections to have equal byte count.
static_assert(sizeof(ble_rawhid_tail_probe_ansi) == sizeof(usb_rawhid_tail_ansi),
    "BLE and USB Raw HID descriptor sections must have equal byte count for the tail-swap");
static_assert(sizeof(ble_rawhid_tail_probe_iso) == sizeof(usb_rawhid_tail_iso),
    "BLE and USB Raw HID descriptor sections must have equal byte count for the tail-swap");

typedef union
{
    uint8_t ansi[sizeof(hid_report_descriptor_ansi)];
    uint8_t iso[sizeof(hid_report_descriptor_iso)];
} usb_desc_storage_t;

#define USB_DESC_BUF_SIZE_MAX (sizeof(usb_desc_storage_t))

typedef struct
{
    const uint8_t * p_descriptor;
    const uint32_t descriptor_size;

    const uint8_t * p_ble_tail_probe;
    const uint32_t ble_tail_probe_size;

    const uint8_t * p_usb_tail;
    const uint32_t usb_tail_size;
} hid_desc_t;

static const hid_desc_t hid_desc_ansi = { .p_descriptor     = hid_report_descriptor_ansi, .descriptor_size     = sizeof( hid_report_descriptor_ansi ),
                                          .p_ble_tail_probe = ble_rawhid_tail_probe_ansi, .ble_tail_probe_size = sizeof( ble_rawhid_tail_probe_ansi ),
                                          .p_usb_tail       = usb_rawhid_tail_ansi,       .usb_tail_size       = sizeof( usb_rawhid_tail_ansi ) };

static const hid_desc_t hid_desc_iso = { .p_descriptor      = hid_report_descriptor_iso,  .descriptor_size     = sizeof( hid_report_descriptor_iso ),
                                          .p_ble_tail_probe = ble_rawhid_tail_probe_iso,  .ble_tail_probe_size = sizeof( ble_rawhid_tail_probe_iso ),
                                          .p_usb_tail       = usb_rawhid_tail_iso,        .usb_tail_size       = sizeof( usb_rawhid_tail_iso ) };

static uint8_t usb_desc_buf[ USB_DESC_BUF_SIZE_MAX ];
static uint8_t usb_desc_buf_len;
static bool    usb_desc_ready = false;

const hid_desc_t * hid_report_descriptor_get( void )
{
    FirmwareVersion::Device device = FirmwareVersion::get_layout();

    if( device == FirmwareVersion::Device::ISO )
    {
        return &hid_desc_iso;
    }
    else
    {
        return &hid_desc_ansi;
    }
}

static void build_usb_descriptor()
{
    const hid_desc_t * p_hid_desc;
    uint32_t base_len;

    if (usb_desc_ready) return;

    /* Get the valid descriptor */
    p_hid_desc = hid_report_descriptor_get( );

    base_len = p_hid_desc->descriptor_size - p_hid_desc->ble_tail_probe_size;

    ASSERT_DYGMA( base_len + p_hid_desc->usb_tail_size <= sizeof(usb_desc_buf), "Insufficient size of the USB descriptor buffer" );

    memcpy( usb_desc_buf,            p_hid_desc->p_descriptor, base_len );
    memcpy( usb_desc_buf + base_len, p_hid_desc->p_usb_tail,   p_hid_desc->usb_tail_size );

    usb_desc_buf_len = p_hid_desc->descriptor_size;
    usb_desc_ready = true;
}

void hid_report_descriptor_usb_get( const uint8_t ** pp_desc, uint32_t * p_desc_len )
{
    build_usb_descriptor();
    *pp_desc    = usb_desc_buf;
    *p_desc_len = usb_desc_buf_len;
}

void hid_report_descriptor_ble_get( const uint8_t ** pp_desc, uint32_t * p_desc_len )
{
    const hid_desc_t * p_hid_desc;

    /* Get the valid descriptor */
    p_hid_desc = hid_report_descriptor_get( );

    *pp_desc = p_hid_desc->p_descriptor;
    *p_desc_len = p_hid_desc->descriptor_size;
}
