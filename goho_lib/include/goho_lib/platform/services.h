#ifndef GOHO_LIB_PLATFORM_SERVICES_H_
#define GOHO_LIB_PLATFORM_SERVICES_H_

#include "goho_lib/platform/types.h"

namespace goho::platform {

/**
 * Validates a non-empty Audio block view without reading or writing samples.
 * The final addressed sample must fit within the declared element capacity;
 * invalid dimensions, pointers, strides, layout, or rate are rejected.
 *
 * @param view Non-owning input view to validate.
 * @return `kOk` when safe to address, otherwise a specific validation error.
 */
Status ValidateAudioBlock(const AudioInputBlockView& view) noexcept;

/**
 * Validates a non-empty Audio block view without reading or writing samples.
 * The final addressed sample must fit within the declared element capacity;
 * invalid dimensions, pointers, strides, layout, or rate are rejected.
 *
 * @param view Non-owning output view to validate.
 * @return `kOk` when safe to address, otherwise a specific validation error.
 */
Status ValidateAudioBlock(const AudioOutputBlockView& view) noexcept;

/**
 * Validates a provider-owned Board identity and capability list without
 * allocating or changing provider state. Identity fields must be non-empty,
 * the array must be present when its count is nonzero, capability kinds must
 * be known and unique, and support claims must retain decision evidence.
 *
 * @param description Immutable provider-owned Board description.
 * @return `kOk` when structurally valid, `kInvalidArgument` for malformed
 *         fields/evidence, or `kUnsupported` for an unknown schema or contract
 *         version. The description and its backing storage remain borrowed.
 */
Status ValidateBoardDescription(
    const BoardCapabilityDescription& description) noexcept;

/**
 * Queries a capability by logical category. An omitted valid category returns
 * state `kUnknown`; it is never treated as supported. A malformed description
 * or invalid enum value is returned in `status`.
 *
 * @param description Provider-owned description to query.
 * @param kind Logical capability category.
 * @return State and logical resource count when the query is well-formed.
 */
CapabilityQueryResult QueryCapability(
    const BoardCapabilityDescription& description,
    CapabilityKind kind) noexcept;

/** Callback invoked by an Audio service for one bounded block. */
using AudioProcessCallback = Status (*)(
    void* context, const AudioInputBlockView& input,
    const AudioOutputBlockView& output) noexcept;

/**
 * Hardware-independent Audio service contract. Implementations own scheduling
 * and callback buffer storage; callback views are borrowed only for the call.
 * The CodecService owns logical Audio format configuration; provider lifecycle
 * Start/Stop controls callback delivery and service quiescence.
 */
class AudioService {
 public:
  virtual ~AudioService() = default;

  /**
   * Installs the callback used when the Platform provider is Running.
   *
   * @param callback Non-null callback invoked by the service.
   * @param context Caller-owned callback context, borrowed until provider Stop
   *                succeeds or the callback is replaced while not Running.
   * @return Operation status; failure preserves the previous callback.
   */
  virtual Status SetCallback(AudioProcessCallback callback,
                             void* context) noexcept = 0;

  /** Returns whether callback input/output exact in-place use is supported. */
  virtual bool SupportsExactInPlace() const noexcept = 0;
};

/**
 * Logical CV/Gate input service. This v1 interface intentionally has no CV or
 * Gate output operation because the approved contract does not define all such
 * request/failure semantics.
 */
class ControlInputService {
 public:
  virtual ~ControlInputService() = default;

  /**
   * Reads one latest CV sample with raw, calibrated, and semantic validity
   * represented separately. Hardware units/ranges are provider-specific.
   *
   * @param logical_channel Zero-based logical input channel.
   * @param raw Required output for the raw ADC code.
   * @param voltage Required output for calibrated volts and validity.
   * @param control Required output for module-semantic value and validity.
   * @return `kOk` with all outputs written, or an error with outputs unchanged.
   */
  virtual Status ReadCv(std::uint32_t logical_channel, RawAdcCode* raw,
                        CalibratedVoltage* voltage,
                        ModuleControlValue* control) noexcept = 0;

  /**
   * Reads the current logical Gate level. Initial state is `kUnknown`; this
   * call does not synthesize an edge when establishing the first valid level.
   *
   * @param logical_channel Zero-based logical input channel.
   * @param level Required output, changed only on success.
   * @return Operation status.
   */
  virtual Status ReadGateLevel(std::uint32_t logical_channel,
                               GateLevel* level) noexcept = 0;

  /**
   * Reads the next event in arrival order.
   *
   * @param event Required output, changed only when an event is returned.
   * @return `kNoData` when the queue is empty; other failures preserve output.
   */
  virtual Status ReadGateEvent(GateEvent* event) noexcept = 0;

  /** Returns sticky overflow state and count without clearing them. */
  virtual Status GetGateQueueStatus(GateQueueStatus* status) const noexcept = 0;

  /**
   * Clears the sticky overflow indication in a non-real-time context. Count
   * reset semantics are not added by this API beyond contract v1.0.0 §11.5.
   */
  virtual Status ClearGateOverflow() noexcept = 0;
};

/** Monotonic, epoch-scoped system clock service. */
class ClockService {
 public:
  virtual ~ClockService() = default;

  /**
   * Reads a timestamp in the provider's currently valid epoch.
   *
   * @param timestamp Required output, changed only on success.
   * @return `kFault` if monotonic time is unavailable; otherwise operation status.
   */
  virtual Status Now(Timestamp* timestamp) const noexcept = 0;
};

/** Bounded allocation service; allocation is forbidden in Audio callbacks/ISR. */
class MemoryService {
 public:
  virtual ~MemoryService() = default;

  /**
   * Allocates an explicitly sized/aligned logical resource.
   *
   * @param request Nonzero byte size, supported alignment, and logical usage.
   * @param allocation Required output, written only after complete success.
   * @return Operation status; failure creates no partial handle or view.
   */
  virtual Status Allocate(const MemoryRequest& request,
                          MemoryAllocation* allocation) noexcept = 0;

  /**
   * Releases a live allocation owned by this service.
   *
   * @param handle Current generation handle returned by Allocate.
   * @return `kInvalidHandle` for stale, unknown, or already released handles;
   *         in-flight DMA resources cannot be released before terminal return.
   */
  virtual Status Release(MemoryHandle handle) noexcept = 0;

 protected:
  /** Creates an opaque handle for a concrete provider implementation. */
  static constexpr MemoryHandle MakeHandle(std::uint32_t slot,
                                           std::uint32_t generation) noexcept {
    return MemoryHandle(slot, generation);
  }

  /** Reads provider-private handle components for validation/table lookup. */
  static constexpr std::uint32_t HandleSlot(MemoryHandle handle) noexcept {
    return handle.slot_;
  }
  static constexpr std::uint32_t HandleGeneration(
      MemoryHandle handle) noexcept {
    return handle.generation_;
  }
};

/** DMA service that exposes logical transfer ownership, not hardware channels. */
class DmaService {
 public:
  virtual ~DmaService() = default;

  /**
   * Submits a bounded range of a memory-service allocation.
   *
   * @param buffer Live memory handle owned by the matching memory service.
   * @param offset_bytes Start offset within the allocation.
   * @param size_bytes Nonzero transfer length in bytes.
   * @param transfer Required output, written only if submission is accepted.
   * @return Accepted submission transfers ownership to in-flight; rejection
   *         leaves CPU ownership unchanged. The provider validates handle,
   *         usage, offset, size, and its own explicit DMA capability.
   */
  virtual Status Submit(MemoryHandle buffer, std::size_t offset_bytes,
                        std::size_t size_bytes,
                        TransferHandle* transfer) noexcept = 0;

  /**
   * Requests cancellation; the request itself is not a terminal confirmation.
   *
   * @param transfer Handle returned by an accepted Submit.
   * @return Operation status; ownership remains in-flight until terminal state.
   */
  virtual Status Cancel(TransferHandle transfer) noexcept = 0;

  /**
   * Queries accepted transfer state. Complete/Error/Cancelled states report
   * CPU ownership only after the provider confirms that terminal state.
   *
   * @param transfer Handle returned by an accepted Submit.
   * @param status Required output, changed only on success.
   * @return Operation status.
   */
  virtual Status Query(TransferHandle transfer,
                       TransferStatus* status) const noexcept = 0;

 protected:
  /** Creates an opaque transfer handle for a concrete provider. */
  static constexpr TransferHandle MakeHandle(
      std::uint32_t slot, std::uint32_t generation) noexcept {
    return TransferHandle(slot, generation);
  }

  /** Reads provider-private transfer handle components for validation. */
  static constexpr std::uint32_t HandleSlot(
      TransferHandle transfer) noexcept {
    return transfer.slot_;
  }
  static constexpr std::uint32_t HandleGeneration(
      TransferHandle transfer) noexcept {
    return transfer.generation_;
  }
};

/** Logical Codec configuration service; physical Codec details remain in BSP. */
class CodecService {
 public:
  virtual ~CodecService() = default;

  /**
   * Configures an explicitly provider-supported logical Audio/Codec format.
   * While running, the provider must stop Audio submission and complete all
   * associated asynchronous work before applying a new configuration.
   *
   * @param configuration Logical channels, rate, capacity, and sample format.
   * @return Unsupported combinations are rejected without silent conversion;
   *         failure preserves prior configuration and running state.
   */
  virtual Status Configure(const AudioConfiguration& configuration) noexcept = 0;
};

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_SERVICES_H_
