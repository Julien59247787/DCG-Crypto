// Copyright (c) 2026 The DailyCrypto developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://www.opensource.org/licenses/mit-license.php.

#include "test/test_pivx.h"

#include "consensus/validation.h"
#include "primitives/block.h"
#include "util/blockstatecatcher.h"
#include "validationinterface.h"

#include <atomic>
#include <future>
#include <thread>

#include <boost/test/unit_test.hpp>

BOOST_FIXTURE_TEST_SUITE(validationinterface_tests, TestingSetup)

static void FireBlockChecked()
{
    CBlock block;
    CValidationState state;
    GetMainSignals().BlockChecked(block, state);
}

class SlowListener : public CValidationInterface
{
public:
    std::promise<void>& entered;
    std::shared_future<void> release;
    std::atomic<bool>& destroyed;
    std::atomic<bool>& aliveAtEnd;
    SlowListener(std::promise<void>& e, std::shared_future<void> r, std::atomic<bool>& d, std::atomic<bool>& a) :
        entered(e), release(r), destroyed(d), aliveAtEnd(a) {}
    ~SlowListener() { destroyed = true; }

protected:
    void BlockChecked(const CBlock&, const CValidationState&) override
    {
        // Local references: the object itself must not be needed to report a failure.
        std::atomic<bool>& d = destroyed;
        std::atomic<bool>& a = aliveAtEnd;
        std::shared_future<void> r = release;
        entered.set_value();
        r.wait();
        a = !d;
    }
};

// A listener released by its owner while one of its callbacks is running must
// stay alive until that callback returns, and be destroyed afterwards.
BOOST_AUTO_TEST_CASE(shared_listener_outlives_running_callback)
{
    std::promise<void> entered, release;
    std::atomic<bool> destroyed{false}, aliveAtEnd{false};
    auto listener = std::make_shared<SlowListener>(entered, release.get_future().share(), destroyed, aliveAtEnd);
    RegisterSharedValidationInterface(listener);

    std::thread caller(FireBlockChecked);
    entered.get_future().wait();
    UnregisterSharedValidationInterface(listener);
    listener.reset();
    BOOST_CHECK(!destroyed);
    release.set_value();
    caller.join();

    BOOST_CHECK(aliveAtEnd);
    BOOST_CHECK(destroyed);
}

// What a staking wallet does for each block found: a short-lived catcher, while
// other threads are firing signals.
BOOST_AUTO_TEST_CASE(block_state_catcher_race)
{
    std::atomic<bool> stop{false};
    std::thread caller([&stop] { while (!stop) FireBlockChecked(); });
    const uint256 hash = CBlock().GetHash();
    for (int i = 0; i < 20000; i++) {
        BlockStateCatcherWrapper sc(hash);
        sc.registerEvent();
    }
    stop = true;
    caller.join();

    BlockStateCatcherWrapper sc(hash);
    sc.registerEvent();
    FireBlockChecked();
    BOOST_CHECK(sc.get().found);
    BOOST_CHECK(!sc.get().stateErrorFound());
}

BOOST_AUTO_TEST_SUITE_END()
