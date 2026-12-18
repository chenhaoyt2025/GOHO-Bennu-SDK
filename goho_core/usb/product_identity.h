#ifndef GOHO_CORE_USB_PRODUCT_IDENTITY_H_
#define GOHO_CORE_USB_PRODUCT_IDENTITY_H_

#include "goho_core/identity/firmware_version.h"

/* Shared C/C++ product identity used by USB descriptors and CDC. */
#ifndef GOHO_USB_PRODUCT_STRING
#if defined(GOHO_GRAPH_PROTOTYPE_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Graph Prototype"
#elif defined(GOHO_BENNU_EX_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Bennu EX"
#elif defined(GOHO_BENNU_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Bennu"
#elif defined(GOHO_PLUTO_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Pluto"
#elif defined(GOHO_RHEA_BUILD) || defined(GOHO_RINGS_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Rhea"
#elif defined(GOHO_ERIS_BUILD)
#define GOHO_USB_PRODUCT_STRING "GOHO Eris"
#else
#define GOHO_USB_PRODUCT_STRING "GOHO Module"
#endif
#endif

#ifndef GOHO_USB_SERIAL_PRODUCT_SUFFIX
#if defined(GOHO_GRAPH_PROTOTYPE_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'G'
#elif defined(GOHO_BENNU_EX_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'X'
#elif defined(GOHO_BENNU_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'B'
#elif defined(GOHO_PLUTO_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'P'
#elif defined(GOHO_RHEA_BUILD) || defined(GOHO_RINGS_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'R'
#elif defined(GOHO_ERIS_BUILD)
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'E'
#else
#define GOHO_USB_SERIAL_PRODUCT_SUFFIX 'M'
#endif
#endif

#ifndef GOHO_PRODUCT_ID
#if defined(GOHO_GRAPH_PROTOTYPE_BUILD)
#define GOHO_PRODUCT_ID 16U
#elif defined(GOHO_BENNU_EX_BUILD)
#define GOHO_PRODUCT_ID 12U
#elif defined(GOHO_BENNU_BUILD)
#define GOHO_PRODUCT_ID 11U
#elif defined(GOHO_PLUTO_BUILD)
#define GOHO_PRODUCT_ID 13U
#elif defined(GOHO_RHEA_BUILD) || defined(GOHO_RINGS_BUILD)
#define GOHO_PRODUCT_ID 14U
#elif defined(GOHO_ERIS_BUILD)
#define GOHO_PRODUCT_ID 15U
#else
#define GOHO_PRODUCT_ID 0U
#endif
#endif

#define GOHO_USB_INTERFACE_STRING_INDEX 0x05U
#define GOHO_USB_PRODUCT_STRING_INDEX 0x02U

/* Product builds may override these at compile time when hardware IDs differ. */
#ifndef GOHO_USB_VID
#define GOHO_USB_VID 1155U
#endif
#ifndef GOHO_USB_PID
#define GOHO_USB_PID 22336U
#endif
#ifndef GOHO_USB_MANUFACTURER_STRING
#define GOHO_USB_MANUFACTURER_STRING "GOHO_v1"
#endif

#endif  // GOHO_CORE_USB_PRODUCT_IDENTITY_H_
