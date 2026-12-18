#ifndef GOHO_LIB_PLATFORM_PROVIDER_H_
#define GOHO_LIB_PLATFORM_PROVIDER_H_

#include "goho_lib/platform/services.h"

namespace goho::platform {

/**
 * Common hardware-independent provider contract implemented by each Board.
 * A provider contains no API for pin numbers or peripheral identifiers. Board
 * selection is explicit at the composition root; unknown profiles must fail
 * rather than silently falling back to another Board.
 */
class PlatformProvider {
 public:
  virtual ~PlatformProvider() = default;

  /**
   * Returns immutable Board identity and capability storage owned by provider.
   * The description and its backing strings/array remain valid until Deinit.
   */
  virtual const BoardCapabilityDescription& DescribeBoard() const noexcept = 0;

  /** Returns the current contract lifecycle state. */
  virtual LifecycleState state() const noexcept = 0;

  /**
   * Initializes from Uninitialized or Stopped. Failure leaves no partial
   * publicly usable service and enters Faulted only as specified by contract.
   */
  virtual Status Init() noexcept = 0;

  /** Starts from Ready; unsupported or invalid transitions preserve state. */
  virtual Status Start() noexcept = 0;

  /** Stops from Running/Ready or performs the approved explicit Faulted stop. */
  virtual Status Stop() noexcept = 0;

  /** Deinitializes only from Stopped; successful deinitialization is terminal. */
  virtual Status Deinit() noexcept = 0;

  /**
   * Retrieves the provider-owned logical Audio service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetAudioService(AudioService** service) noexcept = 0;

  /**
   * Retrieves the provider-owned logical CV/Gate input service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetControlInputService(
      ControlInputService** service) noexcept = 0;

  /**
   * Retrieves the provider-owned monotonic Clock service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetClockService(ClockService** service) noexcept = 0;

  /**
   * Retrieves the provider-owned logical Memory service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetMemoryService(MemoryService** service) noexcept = 0;

  /**
   * Retrieves the provider-owned logical DMA service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetDmaService(DmaService** service) noexcept = 0;

  /**
   * Retrieves the provider-owned logical Codec configuration service.
   *
   * @param service Required output; receives a borrowed pointer only on success.
   * @return `kInvalidArgument` for a null output, or a non-success contract
   *         status when unavailable. Unknown or conflicted capability is never
   *         silently substituted. On success, the pointer remains valid until
   *         successful Deinit; failure preserves output.
   */
  virtual Status GetCodecService(CodecService** service) noexcept = 0;
};

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_PROVIDER_H_
