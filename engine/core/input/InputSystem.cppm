// Copyright © 2026 Caleb Cardin. All rights reserved.
module;
#include "CorvoriumApi.h"
#include "EASTL/vector.h"
#include "EASTL/variant.h"
#include "EASTL/type_traits.h"

export module Input:System;
import :PhysicalState;
import InputConsumer;
import InputRecordListener;

import Event;
namespace Corvorium::Input {

export class CRVM_API InputSystem final : public IInputConsumer {
public:
    InputSystem();
    ~InputSystem() override;

    InputSystem(const InputSystem&) = delete;
    InputSystem& operator=(const InputSystem&) = delete;

    InputSystem(InputSystem&&) noexcept;
    InputSystem& operator=(InputSystem&&) noexcept;

    void Initialize(Event::GlobalEventBus* EventBus);

    void PollInput();

    void Route(IInputRecordListener* Listener, eastl::function<void()>&& ProcessFn);

private:
    eastl::vector<InputRecord> Pending{};
    eastl::vector<InputRecord> Published{};
    eastl::vector<InputRecord> Filtered{};

    PhysicalState PhysicalState{};

    enum class GuardState : u8 {
        Ready,
        Delivered
    } Guard{GuardState::Ready};
    IInputRecordListener* GuardListener{nullptr};
    DeviceFlags FrameInputClaims{};

    /***
     * @brief Delivers a filtered view of events to the listener.
     *
     * Initiates a delivery cycle for the given listener. This call must be
     * paired with a matching call to Commit() before another listener can be
     * delivered.
     *
     * @param Listener Pointer to the listener receiving the input record.
     *                 Must remain valid until Commit() is called with the same listener.
     *
     * @pre No delivery is currently pending (any prior Deliver() call has been committed).
     * @post @p Listener is staged as the active pending listener until Commit() is called.
     */
    void Deliver(IInputRecordListener* Listener);

    /***
     * @brief Finalizes the pending delivery for the specified listener.
     *
     * Completes the delivery cycle started by Deliver() and resets the state
     * so a new delivery can begin.
     *
     * @param Listener Pointer to the listener to commit. Must match the listener
     *                 passed to the preceding Deliver() call.
     *
     * @pre A delivery is currently pending, and @p Listener matches the active
     *      listener from Deliver().
     * @post The pending delivery is cleared, allowing subsequent calls to Deliver().
     *
     * @see Deliver()
     */
    void Commit(IInputRecordListener* Listener);

    // IInputConsumer
    void Submit(InputRecord&& Record) override;

    // InputSystem
    void OnGamepadConnection(u8 Id, bool Connected);
    void FilterEvents(DeviceFlags Claims);
};

void InputSystem::Route(IInputRecordListener* Listener, eastl::function<void()>&& ProcessFn)
{
    Deliver(Listener);
    ProcessFn();
    Commit(Listener);
}

}

