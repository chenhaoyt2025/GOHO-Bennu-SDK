#include "goho_lib/platform/platform.h"

#include <cmath>
#include <limits>

namespace goho::platform {
namespace {

bool IsKnownCapabilityKind(CapabilityKind kind) noexcept {
  switch (kind) {
    case CapabilityKind::kAudioInput:
    case CapabilityKind::kAudioOutput:
    case CapabilityKind::kCvInput:
    case CapabilityKind::kCvOutput:
    case CapabilityKind::kGateInput:
    case CapabilityKind::kGateOutput:
    case CapabilityKind::kClock:
    case CapabilityKind::kMemory:
    case CapabilityKind::kDma:
    case CapabilityKind::kCodec:
    case CapabilityKind::kUsb:
      return true;
  }
  return false;
}

bool IsKnownEvidenceLevel(EvidenceLevel level) noexcept {
  switch (level) {
    case EvidenceLevel::kSynthetic:
    case EvidenceLevel::kUnverified:
    case EvidenceLevel::kInferred:
    case EvidenceLevel::kExtracted:
    case EvidenceLevel::kConfirmed:
    case EvidenceLevel::kConflicted:
      return true;
  }
  return false;
}

bool HasDecisionEvidence(const Capability& capability) noexcept {
  for (std::size_t i = 0U; i < capability.evidence_count; ++i) {
    const EvidenceLevel level = capability.evidence[i].level;
    if (level != EvidenceLevel::kUnverified &&
        level != EvidenceLevel::kConflicted) {
      return true;
    }
  }
  return false;
}

bool IsKnownCapabilityState(CapabilityState state) noexcept {
  switch (state) {
    case CapabilityState::kSupported:
    case CapabilityState::kNotPresent:
    case CapabilityState::kUnknown:
    case CapabilityState::kConflicted:
      return true;
  }
  return false;
}

template <typename Sample>
Status ValidateAudioBlockView(
    const BasicAudioBlockView<Sample>& view) noexcept {
  if (view.data == nullptr || view.frame_count == 0U ||
      view.channel_count == 0U || view.frame_stride == 0U ||
      view.channel_stride == 0U || !std::isfinite(view.sample_rate_hz) ||
      view.sample_rate_hz <= 0.0f) {
    return {ErrorCode::kInvalidArgument};
  }

  std::size_t frame_extent = 0U;
  std::size_t channel_extent = 0U;
  if (view.frame_count - 1U >
          std::numeric_limits<std::size_t>::max() / view.frame_stride ||
      view.channel_count - 1U >
          std::numeric_limits<std::size_t>::max() / view.channel_stride) {
    return {ErrorCode::kCapacityExceeded};
  }
  frame_extent = (view.frame_count - 1U) * view.frame_stride;
  channel_extent = (view.channel_count - 1U) * view.channel_stride;
  if (frame_extent >
      std::numeric_limits<std::size_t>::max() - channel_extent) {
    return {ErrorCode::kCapacityExceeded};
  }
  const std::size_t final_index = frame_extent + channel_extent;
  if (final_index >= view.sample_capacity) {
    return {ErrorCode::kCapacityExceeded};
  }

  switch (view.layout) {
    case AudioLayout::kInterleaved:
      if (view.channel_stride != 1U ||
          view.frame_stride < view.channel_count) {
        return {ErrorCode::kInvalidArgument};
      }
      break;
    case AudioLayout::kPlanar:
      if (view.frame_stride != 1U ||
          view.channel_stride < view.frame_count) {
        return {ErrorCode::kInvalidArgument};
      }
      break;
    default:
      return {ErrorCode::kInvalidArgument};
  }

  return {};
}

}  // namespace

Status ValidateAudioBlock(const AudioInputBlockView& view) noexcept {
  return ValidateAudioBlockView(view);
}

Status ValidateAudioBlock(const AudioOutputBlockView& view) noexcept {
  return ValidateAudioBlockView(view);
}

Status ValidateBoardDescription(
    const BoardCapabilityDescription& description) noexcept {
  if (description.schema_version == 0U ||
      !description.provider_version.specified() ||
      !description.contract_version.specified() ||
      description.identity.stable_id.empty() ||
      description.identity.revision.empty() ||
      description.identity.assembly.empty() ||
      (description.capability_count != 0U &&
       description.capabilities == nullptr)) {
    return {ErrorCode::kInvalidArgument};
  }
  if (description.schema_version != kCapabilitySchemaVersion ||
      description.contract_version.major != kPlatformContractVersion.major ||
      description.contract_version.minor != kPlatformContractVersion.minor ||
      description.contract_version.patch != kPlatformContractVersion.patch) {
    return {ErrorCode::kUnsupported};
  }

  for (std::size_t i = 0U; i < description.capability_count; ++i) {
    const Capability& current = description.capabilities[i];
    if (!IsKnownCapabilityKind(current.kind) ||
        !IsKnownCapabilityState(current.state) ||
        (current.evidence_count != 0U && current.evidence == nullptr)) {
      return {ErrorCode::kInvalidArgument};
    }
    for (std::size_t e = 0U; e < current.evidence_count; ++e) {
      const CapabilityEvidence& evidence = current.evidence[e];
      if (!IsKnownEvidenceLevel(evidence.level) || evidence.source.empty() ||
          evidence.source_version_or_hash.empty()) {
        return {ErrorCode::kInvalidArgument};
      }
    }
    if ((current.state == CapabilityState::kSupported ||
         current.state == CapabilityState::kNotPresent) &&
        !HasDecisionEvidence(current)) {
      return {ErrorCode::kInvalidArgument};
    }
    if (current.state == CapabilityState::kConflicted &&
        current.evidence_count == 0U) {
      return {ErrorCode::kInvalidArgument};
    }
    for (std::size_t j = 0U; j < i; ++j) {
      if (description.capabilities[j].kind == current.kind) {
        return {ErrorCode::kInvalidArgument};
      }
    }
  }

  return {};
}

CapabilityQueryResult QueryCapability(
    const BoardCapabilityDescription& description,
    CapabilityKind kind) noexcept {
  CapabilityQueryResult result;
  if (!IsKnownCapabilityKind(kind)) {
    result.status = {ErrorCode::kInvalidArgument};
    return result;
  }
  const Status valid = ValidateBoardDescription(description);
  if (!valid.ok()) {
    result.status = valid;
    return result;
  }

  for (std::size_t i = 0U; i < description.capability_count; ++i) {
    const Capability& capability = description.capabilities[i];
    if (capability.kind == kind) {
      result.state = capability.state;
      result.logical_resource_count = capability.logical_resource_count;
      return result;
    }
  }

  result.state = CapabilityState::kUnknown;
  return result;
}

}  // namespace goho::platform
