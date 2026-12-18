#ifndef GOHO_LIB_PLATFORM_COMPOSED_PROVIDER_H_
#define GOHO_LIB_PLATFORM_COMPOSED_PROVIDER_H_

#include "goho_lib/platform/provider.h"

namespace goho::platform {

/**
 * Non-owning service bindings used to assemble a provider at a composition
 * root. The composition contains no Board pin, peripheral, or memory-region
 * knowledge; those details remain in a future Board-specific BSP.
 *
 * Every pointer must remain valid until the composition reaches Deinitialized.
 * A non-null service is accepted only when the corresponding capability is
 * explicitly marked Supported in the Board description.
 */
struct ProviderServiceBindings {
  AudioService* audio = nullptr;
  ControlInputService* control_input = nullptr;
  ClockService* clock = nullptr;
  MemoryService* memory = nullptr;
  DmaService* dma = nullptr;
  CodecService* codec = nullptr;
};

/**
 * Lifecycle and service-forwarding shell for a concrete provider composition.
 *
 * This class is an integration primitive, not a GOHO Board provider. It
 * validates an immutable Board capability description and binds already
 * implemented services without inventing hardware identity or electrical
 * behavior. It performs no allocation and is safe to use from the provider
 * lifecycle path; bound services remain responsible for their own realtime
 * contracts.
 */
class ComposedPlatformProvider final : public PlatformProvider {
 public:
  /**
   * Creates an uninitialized composition from immutable provider metadata and
   * borrowed service objects. The metadata and service objects must outlive
   * this provider through successful Deinit.
   */
  ComposedPlatformProvider(const BoardCapabilityDescription& description,
                           const ProviderServiceBindings& bindings) noexcept;

  ~ComposedPlatformProvider() override = default;

  ComposedPlatformProvider(const ComposedPlatformProvider&) = delete;
  ComposedPlatformProvider& operator=(const ComposedPlatformProvider&) = delete;

  const BoardCapabilityDescription& DescribeBoard() const noexcept override;
  LifecycleState state() const noexcept override;
  Status Init() noexcept override;
  Status Start() noexcept override;
  Status Stop() noexcept override;
  Status Deinit() noexcept override;

  Status GetAudioService(AudioService** service) noexcept override;
  Status GetControlInputService(ControlInputService** service) noexcept override;
  Status GetClockService(ClockService** service) noexcept override;
  Status GetMemoryService(MemoryService** service) noexcept override;
  Status GetDmaService(DmaService** service) noexcept override;
  Status GetCodecService(CodecService** service) noexcept override;

 private:
  Status ValidateBindings() const noexcept;
  bool ServicesAccessible() const noexcept;
  bool CapabilityIsSupported(CapabilityKind kind) const noexcept;

  BoardCapabilityDescription description_;
  ProviderServiceBindings bindings_;
  LifecycleState state_ = LifecycleState::kUninitialized;
};

}  // namespace goho::platform

#endif  // GOHO_LIB_PLATFORM_COMPOSED_PROVIDER_H_
