#pragma once

#include <Geode/Geode.hpp>
#include <cstdint>
#include <deque>
#include <string>
#include <type_traits>
#include "ChallengeRules.hpp"

// Owns the one challenge state, saves it after every change, and keeps a
// short numbered log of events so any number of HUDs can animate them.
class ChallengeManager {
public:
    struct Toast {
        std::string text;
        cocos2d::ccColor3B color;
    };
    struct Entry {
        uint64_t seq;
        bool isToast;
        rtc::Event event;
        Toast toast;
    };

    static ChallengeManager* get() {
        static ChallengeManager instance;
        return &instance;
    }

    rtc::Challenge const& state() {
        return m_state;
    }

    // Every change goes through here so it is saved and broadcast.
    template <class F>
    decltype(auto) mutate(F&& fn) {
        if constexpr (std::is_void_v<std::invoke_result_t<F, rtc::Challenge&>>) {
            fn(m_state);
            commit();
        }
        else {
            auto result = fn(m_state);
            commit();
            return result;
        }
    }

    void toast(std::string text, cocos2d::ccColor3B color = {255, 255, 255}) {
        push({++m_seq, true, {}, {std::move(text), color}});
    }

    uint64_t latestSeq() const { return m_seq; }

    // Entries newer than `cursor`; advances the cursor.
    std::vector<Entry> since(uint64_t& cursor) const {
        std::vector<Entry> out;
        for (auto const& e : m_log) {
            if (e.seq > cursor) out.push_back(e);
        }
        cursor = m_seq;
        return out;
    }

    // Level the player most recently opened from the Recent tab; used to
    // decide which PlayLayer sessions belong to the challenge.
    int lastRecentLevel = 0;

private:
    rtc::Challenge m_state;
    std::deque<Entry> m_log;
    uint64_t m_seq = 0;

    ChallengeManager() {
        auto saved = geode::Mod::get()->getSavedValue<std::string>("challenge-state", "");
        if (!saved.empty() && !m_state.load(saved)) {
            geode::log::warn("100LC: saved challenge state was unreadable, starting fresh");
        }
        migrateV1Save();
        m_state.takeEvents();
    }

    // v1.0.0 stored plain counters; carry them over once.
    void migrateV1Save() {
        auto mod = geode::Mod::get();
        if (!mod->hasSavedValue("lives") || mod->hasSavedValue("challenge-state")) return;
        m_state.lives = mod->getSavedValue<int>("lives", 100);
        m_state.skips = mod->getSavedValue<int>("skips", 3);
        m_state.practices = mod->getSavedValue<int>("practices", 3);
        save();
    }

    void save() {
        geode::Mod::get()->setSavedValue<std::string>("challenge-state", m_state.serialize());
        // Write to disk now, not just on exit: a crash mid-run must not
        // lose the challenge. The file is tiny and changes are rare.
        if (auto res = geode::Mod::get()->saveData(); res.isErr()) {
            geode::log::warn("100LC: couldn't save challenge state: {}", res.unwrapErr());
        }
    }

    void commit() {
        save();
        for (auto const& ev : m_state.takeEvents()) {
            push({++m_seq, false, ev, {}});
        }
    }

    void push(Entry e) {
        m_log.push_back(std::move(e));
        while (m_log.size() > 64) m_log.pop_front();
    }
};
