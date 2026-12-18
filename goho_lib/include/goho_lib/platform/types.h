#ifndef GOHO_LIB_PLATFORM_TYPES_H_
#define GOHO_LIB_PLATFORM_TYPES_H_

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace goho::platform {

/**
 * Identifies the stable error categories used by GOHO Platform interfaces.
 * Values are not ABI-stable across contract versions; consumers must compare
 * named enumerators, not their numeric representation.
 */
enum class ErrorCode : std::uint8_t {
  kOk = 0,
  kInvalidArgument,
  kUnsupported,
  kInvalidState,
  kCapacityExceeded,
  kInvalidHandle,
  kFault,
  kNoData,
};

/**
 * Carries a bounded, allocation-free result for a Platform operation.
 * `kOk` means success; all other values indicate that the requested operation
 * did not complete. Error values contain no dynamically allocated message.
 */
struct Status {
  ErrorCode code = ErrorCode::kOk;

  /** Returns whether the operation succeeded. */
  constexpr bool ok() const noexcept { return code == ErrorCode::kOk; }
};

/** Current logical state of one Platform lifecycle instance. */
enum class LifecycleState : std::uint8_t {
  kUninitialized = 0,
  kInitializing,
  kReady,
  kRunning,
  kStopping,
  kStopped,
  kFaulted,
  kDeinitialized,
};

/** Capability categories queryable from a Board provider. */
enum class CapabilityKind : std::uint8_t {
  kAudioInput = 0,
  kAudioOutput,
  kCvInput,
  kCvOutput,
  kGateInput,
  kGateOutput,
  kClock,
  kMemory,
  kDma,
  kCodec,
  kUsb,
};

/**
 * Evidence state for one Board capability. Unknown and conflicted are
 * intentionally distinct from supported and not-present.
 */
enum class CapabilityState : std::uint8_t {
  kSupported = 0,
  kNotPresent,
  kUnknown,
  kConflicted,
};

/** Semantic version metadata for an API schema or Board provider. */
struct SemanticVersion {
  std::uint16_t major = 0U;
  std::uint16_t minor = 0U;
  std::uint16_t patch = 0U;

  /** Returns whether at least one component identifies a specified version. */
  constexpr bool specified() const noexcept {
    return major != 0U || minor != 0U || patch != 0U;
  }
};

/** Evidence grade associated with one Board capability record. */
enum class EvidenceLevel : std::uint8_t {
  kSynthetic = 0,
  kUnverified,
  kInferred,
  kExtracted,
  kConfirmed,
  kConflicted,
};

/**
 * Non-owning pointer to evidence scoped to the enclosing Board identity.
 * Source and version/hash text must remain valid with the containing Board
 * description. Synthetic evidence describes a test fixture, not hardware.
 */
struct CapabilityEvidence {
  std::string_view source;
  std::string_view source_version_or_hash;
  EvidenceLevel level = EvidenceLevel::kUnverified;
};

/**
 * Non-owning identity strings for a Board profile.
 *
 * The strings must remain valid and immutable for the lifetime of the
 * containing BoardCapabilityDescription. They identify a logical profile;
 * this type deliberately contains no pin, peripheral, or register identifiers.
 */
struct BoardIdentity {
  std::string_view stable_id;
  std::string_view revision;
  std::string_view assembly;
};

/**
 * One capability entry in a provider-owned immutable description.
 * `logical_resource_count` is descriptive only and never identifies physical
 * pins, peripherals, or memory regions.
 */
struct Capability {
  CapabilityKind kind = CapabilityKind::kAudioInput;
  CapabilityState state = CapabilityState::kUnknown;
  std::uint32_t logical_resource_count = 0U;
  const CapabilityEvidence* evidence = nullptr;
  std::size_t evidence_count = 0U;
};

/**
 * Non-owning, immutable capability schema supplied by one Platform provider.
 * `capabilities` is an array of `capability_count` unique entries. Storage and
 * all identity strings remain owned by the provider and valid until Deinit.
 */
inline constexpr std::uint32_t kCapabilitySchemaVersion = 1U;
inline constexpr SemanticVersion kPlatformContractVersion{1U, 0U, 0U};

struct BoardCapabilityDescription {
  std::uint32_t schema_version = kCapabilitySchemaVersion;
  SemanticVersion provider_version;
  SemanticVersion contract_version = kPlatformContractVersion;
  BoardIdentity identity;
  const Capability* capabilities = nullptr;
  std::size_t capability_count = 0U;
};

/** Result of looking up one capability in a Board description. */
struct CapabilityQueryResult {
  Status status;
  CapabilityState state = CapabilityState::kUnknown;
  std::uint32_t logical_resource_count = 0U;
};

/** Audio memory layout represented by an AudioBlockView. */
enum class AudioLayout : std::uint8_t {
  kInterleaved = 0,
  kPlanar,
};

/**
 * A bounded view of a consecutive logical audio block.
 *
 * Sample is normally `const float` for input or `float` for output. Capacity is
 * measured in sample elements. `frame_stride` and `channel_stride` are measured
 * in elements. `sample_rate_hz`, sequence, and epoch describe this block; they
 * do not imply a Board-specific rate or channel count. The view never owns its
 * storage and must not outlive the callback that supplied it.
 */
template <typename Sample>
struct BasicAudioBlockView {
  Sample* data = nullptr;
  std::size_t sample_capacity = 0U;
  std::size_t frame_count = 0U;
  std::size_t channel_count = 0U;
  std::size_t frame_stride = 0U;
  std::size_t channel_stride = 0U;
  AudioLayout layout = AudioLayout::kInterleaved;
  float sample_rate_hz = 0.0f;
  std::uint64_t sequence = 0U;
  std::uint64_t epoch = 0U;
};

using AudioInputBlockView = BasicAudioBlockView<const float>;
using AudioOutputBlockView = BasicAudioBlockView<float>;

/** Raw converter representation; it is not a voltage or module control value. */
struct RawAdcCode {
  std::uint32_t value = 0U;
};

/** Validity of a calibrated or module-semantic control reading. */
enum class ReadingValidity : std::uint8_t {
  kValid = 0,
  kInvalid,
};

/** State of the Board-scoped calibration used for a CV reading. */
enum class CalibrationState : std::uint8_t {
  kUnavailable = 0,
  kValid,
  kInvalid,
};

/** Explicitly voltage-valued result of Board-scoped calibration. */
struct CalibratedVoltage {
  float volts = 0.0f;
  CalibrationState calibration = CalibrationState::kUnavailable;
  ReadingValidity validity = ReadingValidity::kInvalid;
};

/** A logical control quantity with no implied universal numeric range. */
struct ModuleControlValue {
  float value = 0.0f;
  ReadingValidity validity = ReadingValidity::kInvalid;
};

/** Gate level and discrete transition events are separate concepts. */
enum class GateLevel : std::uint8_t {
  kUnknown = 0,
  kLow,
  kHigh,
};

enum class GateEventKind : std::uint8_t {
  kRise = 0,
  kFall,
  kTrigger,
};

/** A logical Gate/Trigger event tied to the Audio frame domain. */
struct GateEvent {
  GateEventKind kind = GateEventKind::kTrigger;
  std::uint64_t audio_block_sequence = 0U;
  std::uint64_t epoch = 0U;
  std::uint32_t frame_offset = 0U;
};

/** Status of the bounded Gate input event queue. */
struct GateQueueStatus {
  bool overflow_sticky = false;
  std::uint64_t overflow_count = 0U;
};

/** Monotonic system timestamp; it is not an Audio frame counter. */
struct Timestamp {
  std::uint64_t tick = 0U;
  std::uint64_t ticks_per_second = 0U;
  std::uint64_t epoch = 0U;
};

/** Logical intent for a bounded allocation; no physical memory region is named. */
enum class MemoryUsage : std::uint8_t {
  kGeneral = 0,
  kAudio,
  kDmaTransfer,
};

/** Opaque allocation identity; only a MemoryService implementation may create it. */
class MemoryHandle {
 public:
  constexpr MemoryHandle() noexcept = default;
  constexpr bool valid() const noexcept { return generation_ != 0U; }

 private:
  constexpr MemoryHandle(std::uint32_t slot, std::uint32_t generation) noexcept
      : slot_(slot), generation_(generation) {}

  std::uint32_t slot_ = 0U;
  std::uint32_t generation_ = 0U;
  friend class MemoryService;
};

/** Bounded allocation request, with byte units and explicit alignment. */
struct MemoryRequest {
  std::size_t size_bytes = 0U;
  std::size_t alignment_bytes = 0U;
  MemoryUsage usage = MemoryUsage::kGeneral;
};

/** Caller-borrowed view paired with an owner-controlled generation handle. */
struct MemoryAllocation {
  MemoryHandle handle;
  void* data = nullptr;
  std::size_t capacity_bytes = 0U;
};

/** Opaque identity for one accepted asynchronous transfer. */
class TransferHandle {
 public:
  constexpr TransferHandle() noexcept = default;
  constexpr bool valid() const noexcept { return generation_ != 0U; }

 private:
  constexpr TransferHandle(std::uint32_t slot,
                           std::uint32_t generation) noexcept
      : slot_(slot), generation_(generation) {}

  std::uint32_t slot_ = 0U;
  std::uint32_t generation_ = 0U;
  friend class DmaService;
};

enum class BufferOwnership : std::uint8_t {
  kCpuOwned = 0,
  kInFlight,
};

enum class TransferState : std::uint8_t {
  kInFlight = 0,
  kComplete,
  kError,
  kCancelled,
};

/** Transfer query result. A terminal state always returns CPU ownership. */
struct TransferStatus {
  TransferState state = TransferState::kInFlight;
  BufferOwnership buffer_ownership = BufferOwnership::kInFlight;
  ErrorCode terminal_error = ErrorCode::kOk;
};

/** Public logical sample representation offered to module callbacks. */
enum class SampleFormat : std::uint8_t {
  kFloat32 = 0,
};

/**
 * A requested logical Codec/Audio configuration. Zero dimensions and invalid
 * rates are rejected; no Board-specific defaults are implied.
 */
struct AudioConfiguration {
  std::uint32_t input_channels = 0U;
  std::uint32_t output_channels = 0U;
  std::size_t frame_capacity = 0U;
  float sample_rate_hz = 0.0f;
  SampleFormat sample_format = SampleFormat::kFloat32;
};

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_TYPES_H_
