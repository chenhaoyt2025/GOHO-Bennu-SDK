/** Independent UAC2 playback and capture functions for GOHO Bennu.
 *
 *  Playback and capture use separate Audio Interface Collections so that a
 *  host opening only the recording stream does not activate playback.
 *
 *  Playback:
 *      USB OUT -> [IT 0x01 USB streaming] -> [FU 0x02 mute, volume]
 *              -> [OT 0x03 line out]
 *  Capture:
 *      line in -> [IT 0x11 line in] -> [OT 0x13 USB streaming]
 *
 *  Based on TinyUSB's UAC2 examples (MIT License,
 *  Copyright (c) 2020 Ha Thach, tinyusb.org).
 */
#pragma once
#ifndef USB_DESCRIPTORS_H_
#define USB_DESCRIPTORS_H_

enum
{
    ITF_NUM_AUDIO_PLAYBACK_CONTROL = 0,
    ITF_NUM_AUDIO_PLAYBACK_STREAMING = 1,
    ITF_NUM_AUDIO_CAPTURE_CONTROL = 2,
    ITF_NUM_AUDIO_CAPTURE_STREAMING = 3,
    ITF_NUM_CDC = 4,
    ITF_NUM_CDC_DATA = 5,
    ITF_NUM_MIDI = 6,
    ITF_NUM_MIDI_STREAM = 7,
    ITF_NUM_TOTAL = 8
};

#define ITF_NUM_AUDIO_PLAYBACK_TOTAL 2
#define ITF_NUM_AUDIO_CAPTURE_TOTAL 2

// Playback Audio Function entity IDs.
#define UAC2_PLAYBACK_ENTITY_CLOCK 0x04
#define UAC2_PLAYBACK_ENTITY_INPUT_TERMINAL 0x01
#define UAC2_PLAYBACK_ENTITY_FEATURE_UNIT 0x02
#define UAC2_PLAYBACK_ENTITY_OUTPUT_TERMINAL 0x03

// Capture Audio Function entity IDs.
#define UAC2_CAPTURE_ENTITY_CLOCK 0x14
#define UAC2_CAPTURE_ENTITY_INPUT_TERMINAL 0x11
#define UAC2_CAPTURE_ENTITY_OUTPUT_TERMINAL 0x13

// USB terminal type "Line connector" (External Terminal Types, 0x0603).
#define GOHO_USB_TERM_TYPE_LINE 0x0603

#define GOHO_USB_CHANNEL_CONFIG_STEREO \
    (AUDIO20_CHANNEL_CONFIG_FRONT_LEFT | AUDIO20_CHANNEL_CONFIG_FRONT_RIGHT)

#define GOHO_UAC2_PLAYBACK_AC_ENTITY_LEN                                   \
    (TUD_AUDIO20_DESC_CLK_SRC_LEN + TUD_AUDIO20_DESC_INPUT_TERM_LEN        \
     + TUD_AUDIO20_DESC_FEATURE_UNIT_LEN(2)                                \
     + TUD_AUDIO20_DESC_OUTPUT_TERM_LEN)

#define GOHO_UAC2_CAPTURE_AC_ENTITY_LEN                                    \
    (TUD_AUDIO20_DESC_CLK_SRC_LEN + TUD_AUDIO20_DESC_INPUT_TERM_LEN        \
     + TUD_AUDIO20_DESC_OUTPUT_TERM_LEN)

#define GOHO_UAC2_PLAYBACK_STREAM_LEN                                      \
    (TUD_AUDIO20_DESC_STD_AS_LEN + TUD_AUDIO20_DESC_STD_AS_LEN             \
     + TUD_AUDIO20_DESC_CS_AS_INT_LEN + TUD_AUDIO20_DESC_TYPE_I_FORMAT_LEN \
     + TUD_AUDIO20_DESC_STD_AS_ISO_EP_LEN                                  \
     + TUD_AUDIO20_DESC_CS_AS_ISO_EP_LEN                                   \
     + TUD_AUDIO20_DESC_STD_AS_ISO_FB_EP_LEN)

#define GOHO_UAC2_CAPTURE_STREAM_LEN                                       \
    (TUD_AUDIO20_DESC_STD_AS_LEN + TUD_AUDIO20_DESC_STD_AS_LEN             \
     + TUD_AUDIO20_DESC_CS_AS_INT_LEN + TUD_AUDIO20_DESC_TYPE_I_FORMAT_LEN \
     + TUD_AUDIO20_DESC_STD_AS_ISO_EP_LEN                                  \
     + TUD_AUDIO20_DESC_CS_AS_ISO_EP_LEN)

#define GOHO_UAC2_PLAYBACK_DESC_LEN                                        \
    (TUD_AUDIO20_DESC_IAD_LEN + TUD_AUDIO20_DESC_STD_AC_LEN                \
     + TUD_AUDIO20_DESC_CS_AC_LEN + GOHO_UAC2_PLAYBACK_AC_ENTITY_LEN       \
     + GOHO_UAC2_PLAYBACK_STREAM_LEN)

#define GOHO_UAC2_CAPTURE_DESC_LEN                                         \
    (TUD_AUDIO20_DESC_IAD_LEN + TUD_AUDIO20_DESC_STD_AC_LEN                \
     + TUD_AUDIO20_DESC_CS_AC_LEN + GOHO_UAC2_CAPTURE_AC_ENTITY_LEN        \
     + GOHO_UAC2_CAPTURE_STREAM_LEN)

#define GOHO_UAC2_DESC_LEN \
    (GOHO_UAC2_PLAYBACK_DESC_LEN + GOHO_UAC2_CAPTURE_DESC_LEN)

#define GOHO_UAC2_PLAYBACK_DESCRIPTOR(_stridx, _epout, _epfb, _epsize)                          \
    TUD_AUDIO20_DESC_IAD(ITF_NUM_AUDIO_PLAYBACK_CONTROL, ITF_NUM_AUDIO_PLAYBACK_TOTAL, 0x00),     \
    TUD_AUDIO20_DESC_STD_AC(ITF_NUM_AUDIO_PLAYBACK_CONTROL, 0x00, _stridx),                       \
    TUD_AUDIO20_DESC_CS_AC(0x0200, AUDIO20_FUNC_IO_BOX, GOHO_UAC2_PLAYBACK_AC_ENTITY_LEN,         \
                           AUDIO20_CS_AS_INTERFACE_CTRL_LATENCY_POS),                             \
    TUD_AUDIO20_DESC_CLK_SRC(UAC2_PLAYBACK_ENTITY_CLOCK,                                         \
                             AUDIO20_CLOCK_SOURCE_ATT_INT_FIX_CLK,                                \
                             (AUDIO20_CTRL_R << AUDIO20_CLOCK_SOURCE_CTRL_CLK_FRQ_POS)            \
                                 | (AUDIO20_CTRL_R << AUDIO20_CLOCK_SOURCE_CTRL_CLK_VAL_POS),     \
                             0x00, 0x00),                                                         \
    TUD_AUDIO20_DESC_INPUT_TERM(UAC2_PLAYBACK_ENTITY_INPUT_TERMINAL,                             \
                                AUDIO_TERM_TYPE_USB_STREAMING, 0x00,                              \
                                UAC2_PLAYBACK_ENTITY_CLOCK, GOHO_UAC2_N_CHANNELS,                \
                                GOHO_USB_CHANNEL_CONFIG_STEREO, 0x00, 0x0000, 0x00),                 \
    TUD_AUDIO20_DESC_FEATURE_UNIT(UAC2_PLAYBACK_ENTITY_FEATURE_UNIT,                             \
                                  UAC2_PLAYBACK_ENTITY_INPUT_TERMINAL, 0x00,                       \
                                  (AUDIO20_CTRL_RW << AUDIO20_FEATURE_UNIT_CTRL_MUTE_POS)         \
                                      | (AUDIO20_CTRL_RW << AUDIO20_FEATURE_UNIT_CTRL_VOLUME_POS),\
                                  0x00000000, 0x00000000),                                        \
    TUD_AUDIO20_DESC_OUTPUT_TERM(UAC2_PLAYBACK_ENTITY_OUTPUT_TERMINAL,                           \
                                 GOHO_USB_TERM_TYPE_LINE, 0x00,                                     \
                                 UAC2_PLAYBACK_ENTITY_FEATURE_UNIT,                               \
                                 UAC2_PLAYBACK_ENTITY_CLOCK, 0x0000, 0x00),                       \
    TUD_AUDIO20_DESC_STD_AS_INT(ITF_NUM_AUDIO_PLAYBACK_STREAMING, 0x00, 0x00, 0x00),              \
    TUD_AUDIO20_DESC_STD_AS_INT(ITF_NUM_AUDIO_PLAYBACK_STREAMING, 0x01, 0x02, 0x00),              \
    TUD_AUDIO20_DESC_CS_AS_INT(UAC2_PLAYBACK_ENTITY_INPUT_TERMINAL, AUDIO20_CTRL_NONE,            \
                               AUDIO20_FORMAT_TYPE_I, AUDIO20_DATA_FORMAT_TYPE_I_PCM,             \
                               GOHO_UAC2_N_CHANNELS, GOHO_USB_CHANNEL_CONFIG_STEREO, 0x00),          \
    TUD_AUDIO20_DESC_TYPE_I_FORMAT(GOHO_UAC2_BYTES_PER_SAMPLE, GOHO_UAC2_RESOLUTION),           \
    TUD_AUDIO20_DESC_STD_AS_ISO_EP(_epout,                                                        \
                                   (uint8_t)((uint8_t)TUSB_XFER_ISOCHRONOUS                       \
                                             | (uint8_t)TUSB_ISO_EP_ATT_ASYNCHRONOUS              \
                                             | (uint8_t)TUSB_ISO_EP_ATT_DATA),                    \
                                   _epsize, 0x01),                                                \
    TUD_AUDIO20_DESC_CS_AS_ISO_EP(AUDIO20_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK,               \
                                  AUDIO20_CTRL_NONE,                                              \
                                  AUDIO20_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_MILLISEC, 0x0001),   \
    TUD_AUDIO20_DESC_STD_AS_ISO_FB_EP(_epfb, 4, 0x01)

#define GOHO_UAC2_CAPTURE_DESCRIPTOR(_stridx, _epin, _epsize)                                   \
    TUD_AUDIO20_DESC_IAD(ITF_NUM_AUDIO_CAPTURE_CONTROL, ITF_NUM_AUDIO_CAPTURE_TOTAL, 0x00),       \
    TUD_AUDIO20_DESC_STD_AC(ITF_NUM_AUDIO_CAPTURE_CONTROL, 0x00, _stridx),                        \
    TUD_AUDIO20_DESC_CS_AC(0x0200, AUDIO20_FUNC_IO_BOX, GOHO_UAC2_CAPTURE_AC_ENTITY_LEN,           \
                           AUDIO20_CS_AS_INTERFACE_CTRL_LATENCY_POS),                             \
    TUD_AUDIO20_DESC_CLK_SRC(UAC2_CAPTURE_ENTITY_CLOCK,                                          \
                             AUDIO20_CLOCK_SOURCE_ATT_INT_FIX_CLK,                                \
                             (AUDIO20_CTRL_R << AUDIO20_CLOCK_SOURCE_CTRL_CLK_FRQ_POS)            \
                                 | (AUDIO20_CTRL_R << AUDIO20_CLOCK_SOURCE_CTRL_CLK_VAL_POS),     \
                             0x00, 0x00),                                                         \
    TUD_AUDIO20_DESC_INPUT_TERM(UAC2_CAPTURE_ENTITY_INPUT_TERMINAL,                              \
                                GOHO_USB_TERM_TYPE_LINE, 0x00,                                      \
                                UAC2_CAPTURE_ENTITY_CLOCK, GOHO_UAC2_N_CHANNELS,                 \
                                GOHO_USB_CHANNEL_CONFIG_STEREO, 0x00, 0x0000, 0x00),                 \
    TUD_AUDIO20_DESC_OUTPUT_TERM(UAC2_CAPTURE_ENTITY_OUTPUT_TERMINAL,                            \
                                 AUDIO_TERM_TYPE_USB_STREAMING, 0x00,                             \
                                 UAC2_CAPTURE_ENTITY_INPUT_TERMINAL,                              \
                                 UAC2_CAPTURE_ENTITY_CLOCK, 0x0000, 0x00),                        \
    TUD_AUDIO20_DESC_STD_AS_INT(ITF_NUM_AUDIO_CAPTURE_STREAMING, 0x00, 0x00, 0x00),               \
    TUD_AUDIO20_DESC_STD_AS_INT(ITF_NUM_AUDIO_CAPTURE_STREAMING, 0x01, 0x01, 0x00),               \
    TUD_AUDIO20_DESC_CS_AS_INT(UAC2_CAPTURE_ENTITY_OUTPUT_TERMINAL, AUDIO20_CTRL_NONE,             \
                               AUDIO20_FORMAT_TYPE_I, AUDIO20_DATA_FORMAT_TYPE_I_PCM,              \
                               GOHO_UAC2_N_CHANNELS, GOHO_USB_CHANNEL_CONFIG_STEREO, 0x00),           \
    TUD_AUDIO20_DESC_TYPE_I_FORMAT(GOHO_UAC2_BYTES_PER_SAMPLE, GOHO_UAC2_RESOLUTION),            \
    TUD_AUDIO20_DESC_STD_AS_ISO_EP(_epin,                                                          \
                                   (uint8_t)((uint8_t)TUSB_XFER_ISOCHRONOUS                        \
                                             | (uint8_t)TUSB_ISO_EP_ATT_ASYNCHRONOUS               \
                                             | (uint8_t)TUSB_ISO_EP_ATT_DATA),                     \
                                   _epsize, 0x01),                                                 \
    TUD_AUDIO20_DESC_CS_AS_ISO_EP(AUDIO20_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK,                \
                                  AUDIO20_CTRL_NONE,                                              \
                                  AUDIO20_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000)

#ifdef __cplusplus
extern "C"
{
#endif

/** Whether the host has asked for the Microsoft OS 2.0 descriptors. */
bool usb_host_is_windows(void);

/** Forget the host, on a bus reset or disconnect. */
void usb_host_forget(void);

#ifdef __cplusplus
}
#endif

#endif
