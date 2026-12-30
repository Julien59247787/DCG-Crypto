// Copyright (c) 2021 The PIVX Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or https://www.opensource.org/licenses/mit-license.php.

#ifndef PIVX_BLOCKSTATECATCHER_H
#define PIVX_BLOCKSTATECATCHER_H

#include "consensus/validation.h"
#include "validationinterface.h"

#include <memory>

/**
 * Validation interface listener used to get feedback from ProcessNewBlock result.
 */
class BlockStateCatcher : public CValidationInterface
{
public:
    uint256 hash;
    bool found;
    CValidationState state;

    explicit BlockStateCatcher(const uint256& hashIn) : hash(hashIn), found(false), state(){};
    void setBlockHash(const uint256& _hash) { clear(); hash = _hash; }
    void clear() { hash.SetNull(); found = false; state = CValidationState(); }
    bool stateErrorFound() { return found && state.IsError(); }

protected:
    virtual void BlockChecked(const CBlock& block, const CValidationState& stateIn) {
        if (block.GetHash() != hash) return;
        found = true;
        state = stateIn;
    };
};

/**
 * Owns a BlockStateCatcher through a shared pointer: a callback already running
 * on the scheduler thread keeps the listener alive, even when the thread that
 * created it (the staking thread, for example) has already moved on.
 */
class BlockStateCatcherWrapper
{
private:
    std::shared_ptr<BlockStateCatcher> stateCatcher;
    bool isRegistered{false};

public:
    explicit BlockStateCatcherWrapper(const uint256& hashIn) : stateCatcher(std::make_shared<BlockStateCatcher>(hashIn)) {}
    ~BlockStateCatcherWrapper() { if (isRegistered) UnregisterSharedValidationInterface(stateCatcher); }
    BlockStateCatcherWrapper(const BlockStateCatcherWrapper&) = delete;
    BlockStateCatcherWrapper& operator=(const BlockStateCatcherWrapper&) = delete;
    void registerEvent() { RegisterSharedValidationInterface(stateCatcher); isRegistered = true; }
    BlockStateCatcher& get() const { return *stateCatcher; }
};

#endif //PIVX_BLOCKSTATECATCHER_H
