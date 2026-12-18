#include "bennu/drivers/driver_manifest.h"

namespace beads::goho_hw {
namespace {

const goho::driver::MaturityRecord kDriverManifest[] = {
    {
        "beads.cv_adc",
        "GOHO adapter around the BEADS STM32H743 ADC1/DMA path",
        "GOHO adapter plus retained upstream BEADS notices",
        "BEADS/GOHO STM32H743 CV inputs",
        "Electrical transfer and CV calibration remain hardware-unverified",
        goho::driver::Maturity::kBeta,
        true,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kNotRun,
    },
    {
        "beads.pot_mux_4051",
        "GOHO adapter around the BEADS ADC3/TIM8/DMA 4051 scan",
        "GOHO adapter plus retained upstream BEADS notices",
        "BEADS/GOHO STM32H743 front-panel pots",
        "Mux settling and analog accuracy remain hardware-unverified",
        goho::driver::Maturity::kBeta,
        true,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kNotRun,
    },
    {
        "beads.front_panel_buttons",
        "GOHO generic debouncer bound to the BEADS GPIO map",
        "GOHO adapter plus retained upstream BEADS notices",
        "BEADS/GOHO active-low front-panel buttons",
        "Switch bounce and USB pin multiplexing remain hardware-unverified",
        goho::driver::Maturity::kBeta,
        true,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kNotRun,
    },
    {
        "beads.pcm3060_codec",
        "GOHO PCM3060 format contract bound to the existing SAI1/DMA path",
        "GOHO adapter plus retained upstream BEADS notices",
        "BEADS/GOHO PCM3060 stereo codec",
        "Codec clock waveform, audio noise, and long-run DMA remain unverified",
        goho::driver::Maturity::kBeta,
        true,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kPass,
        goho::driver::VerificationState::kNotRun,
    },
};

}  // namespace

const goho::driver::MaturityRecord* DriverMaturityManifest(
    std::size_t* count) noexcept {
  if (count != nullptr) {
    *count = sizeof(kDriverManifest) / sizeof(kDriverManifest[0]);
  }
  return kDriverManifest;
}

}  // namespace beads::goho_hw
