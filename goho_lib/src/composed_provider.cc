#include "goho_lib/platform/composed_provider.h"

namespace goho::platform {
namespace {

bool IsActiveState(LifecycleState state) noexcept {
  return state == LifecycleState::kReady ||
         state == LifecycleState::kRunning ||
         state == LifecycleState::kStopped;
}

}  // namespace

ComposedPlatformProvider::ComposedPlatformProvider(
    const BoardCapabilityDescription& description,
    const ProviderServiceBindings& bindings) noexcept
    : description_(description), bindings_(bindings) {}

const BoardCapabilityDescription& ComposedPlatformProvider::DescribeBoard()
    const noexcept {
  return description_;
}

LifecycleState ComposedPlatformProvider::state() const noexcept {
  return state_;
}

Status ComposedPlatformProvider::ValidateBindings() const noexcept {
  const Status description_status = ValidateBoardDescription(description_);
  if (!description_status.ok()) {
    return description_status;
  }

  const auto capability_is_supported =
      [this](CapabilityKind kind, Status* status) noexcept {
        const CapabilityQueryResult capability =
            QueryCapability(description_, kind);
        *status = capability.status;
        return capability.status.ok() &&
               capability.state == CapabilityState::kSupported;
      };

  Status status;
  const bool audio_supported =
      capability_is_supported(CapabilityKind::kAudioInput, &status);
  if (!status.ok()) {
    return status;
  }
  const bool audio_output_supported =
      capability_is_supported(CapabilityKind::kAudioOutput, &status);
  if (!status.ok()) {
    return status;
  }
  const bool control_supported =
      capability_is_supported(CapabilityKind::kCvInput, &status);
  if (!status.ok()) {
    return status;
  }
  const bool gate_supported =
      capability_is_supported(CapabilityKind::kGateInput, &status);
  if (!status.ok()) {
    return status;
  }

  struct Binding {
    bool supported;
    const void* service;
  };
  const Binding bindings[] = {
      {audio_supported || audio_output_supported, bindings_.audio},
      {control_supported || gate_supported, bindings_.control_input},
      {capability_is_supported(CapabilityKind::kClock, &status),
       bindings_.clock},
      {capability_is_supported(CapabilityKind::kMemory, &status),
       bindings_.memory},
      {capability_is_supported(CapabilityKind::kDma, &status), bindings_.dma},
      {capability_is_supported(CapabilityKind::kCodec, &status),
       bindings_.codec},
  };

  for (const Binding& binding : bindings) {
    if (!status.ok()) {
      return status;
    }
    if (binding.supported != (binding.service != nullptr)) {
      // A composition must fail closed instead of exposing a service whose
      // capability evidence does not explicitly authorize that service.
      return {ErrorCode::kInvalidArgument};
    }
  }

  for (std::size_t i = 0U; i < description_.capability_count; ++i) {
    const Capability& capability = description_.capabilities[i];
    const bool has_public_binding =
        capability.kind == CapabilityKind::kAudioInput ||
        capability.kind == CapabilityKind::kAudioOutput ||
        capability.kind == CapabilityKind::kCvInput ||
        capability.kind == CapabilityKind::kGateInput ||
        capability.kind == CapabilityKind::kClock ||
        capability.kind == CapabilityKind::kMemory ||
        capability.kind == CapabilityKind::kDma ||
        capability.kind == CapabilityKind::kCodec;
    if (!has_public_binding &&
        capability.state == CapabilityState::kSupported) {
      // The v1 provider interface has no output-control or USB service
      // retrieval method. Rejecting such a claim avoids silent capability
      // loss while the public interface remains intentionally narrower.
      return {ErrorCode::kUnsupported};
    }
  }
  return {};
}

bool ComposedPlatformProvider::ServicesAccessible() const noexcept {
  return IsActiveState(state_);
}

bool ComposedPlatformProvider::CapabilityIsSupported(
    CapabilityKind kind) const noexcept {
  const CapabilityQueryResult capability = QueryCapability(description_, kind);
  return capability.status.ok() &&
         capability.state == CapabilityState::kSupported;
}

Status ComposedPlatformProvider::Init() noexcept {
  if (state_ != LifecycleState::kUninitialized &&
      state_ != LifecycleState::kStopped) {
    return {ErrorCode::kInvalidState};
  }
  const Status bindings_status = ValidateBindings();
  if (!bindings_status.ok()) {
    return bindings_status;
  }
  state_ = LifecycleState::kReady;
  return {};
}

Status ComposedPlatformProvider::Start() noexcept {
  if (state_ != LifecycleState::kReady) {
    return {ErrorCode::kInvalidState};
  }
  state_ = LifecycleState::kRunning;
  return {};
}

Status ComposedPlatformProvider::Stop() noexcept {
  if (state_ != LifecycleState::kReady &&
      state_ != LifecycleState::kRunning) {
    return {ErrorCode::kInvalidState};
  }
  state_ = LifecycleState::kStopped;
  return {};
}

Status ComposedPlatformProvider::Deinit() noexcept {
  if (state_ != LifecycleState::kStopped) {
    return {ErrorCode::kInvalidState};
  }
  state_ = LifecycleState::kDeinitialized;
  return {};
}

Status ComposedPlatformProvider::GetAudioService(
    AudioService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if ((!CapabilityIsSupported(CapabilityKind::kAudioInput) &&
       !CapabilityIsSupported(CapabilityKind::kAudioOutput)) ||
      bindings_.audio == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.audio;
  return {};
}

Status ComposedPlatformProvider::GetControlInputService(
    ControlInputService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if ((!CapabilityIsSupported(CapabilityKind::kCvInput) &&
       !CapabilityIsSupported(CapabilityKind::kGateInput)) ||
      bindings_.control_input == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.control_input;
  return {};
}

Status ComposedPlatformProvider::GetClockService(ClockService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if (!CapabilityIsSupported(CapabilityKind::kClock) ||
      bindings_.clock == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.clock;
  return {};
}

Status ComposedPlatformProvider::GetMemoryService(
    MemoryService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if (!CapabilityIsSupported(CapabilityKind::kMemory) ||
      bindings_.memory == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.memory;
  return {};
}

Status ComposedPlatformProvider::GetDmaService(DmaService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if (!CapabilityIsSupported(CapabilityKind::kDma) ||
      bindings_.dma == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.dma;
  return {};
}

Status ComposedPlatformProvider::GetCodecService(
    CodecService** service) noexcept {
  if (service == nullptr) {
    return {ErrorCode::kInvalidArgument};
  }
  if (!ServicesAccessible()) {
    return {ErrorCode::kInvalidState};
  }
  if (!CapabilityIsSupported(CapabilityKind::kCodec) ||
      bindings_.codec == nullptr) {
    return {ErrorCode::kUnsupported};
  }
  *service = bindings_.codec;
  return {};
}

}  // namespace goho::platform
