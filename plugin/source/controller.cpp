#include "controller.h"
#include "format.h"
#include "ids.h"
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ustring.h"
#include "pluginterfaces/vst/ivstplugview.h"
#include <array>
#include <cstdlib>
#include <cstring>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <spawn.h>
extern char** environ;
#endif
#if NNV_WITH_EDITOR
#include "editor.h"
#endif

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace nnv::vst {

namespace {
// One parameter class for every registry entry: stable decimal ID, §03.1 display and text entry.
class NnvParameter : public Parameter {
public:
    explicit NnvParameter(int index) : desc_(nnv::desc(index)) {
        UString(info.title, str16BufferSize(String128)).fromAscii(std::string(desc_.name).c_str());
        UString(info.shortTitle, str16BufferSize(String128)).fromAscii(std::string(desc_.shortName).c_str());
        UString(info.units, str16BufferSize(String128)).fromAscii(std::string(desc_.unit).c_str());
        info.id = desc_.id;
        info.stepCount = nnv::isDiscrete(desc_) ? desc_.steps : 0;
        info.defaultNormalizedValue = nnv::defaultNormalized(desc_);
        info.unitId = kRootUnitId;
        info.flags = ParameterInfo::kCanAutomate;
        if (desc_.id == kBypass) info.flags |= ParameterInfo::kIsBypass;
        if (nnv::isDiscrete(desc_) && desc_.domain != Domain::Integer) info.flags |= ParameterInfo::kIsList;
        setNormalized(info.defaultNormalizedValue);
    }
    void toString(ParamValue v, String128 string) const SMTG_OVERRIDE {
        UString(string, str16BufferSize(String128)).fromAscii(formatNormalized(desc_, v).c_str());
    }
    bool fromString(const TChar* string, ParamValue& v) const SMTG_OVERRIDE {
        char a[128];
        UString(const_cast<TChar*>(string), str16BufferSize(String128)).toAscii(a, sizeof a);
        return parseText(desc_, a, v);
    }
    ParamValue toPlain(ParamValue v) const SMTG_OVERRIDE { return nnv::toPhysical(desc_, v); }
    ParamValue toNormalized(ParamValue p) const SMTG_OVERRIDE { return nnv::toNormalized(desc_, p); }
private:
    const nnv::ParamDesc& desc_;
};
bool readAll(IBStream* s, std::vector<uint8_t>& out, size_t cap) {
    out.clear();
    uint8_t buf[4096];
    int32 got = 0;
    while (out.size() <= cap) {
        if (s->read(buf, sizeof buf, &got) != kResultOk || got <= 0) break;
        out.insert(out.end(), buf, buf + got);
    }
    return out.size() <= cap;
}
} // namespace

tresult PLUGIN_API Controller::initialize(FUnknown* context) {
    const tresult r = EditControllerEx1::initialize(context);
    if (r != kResultOk) return r;
    for (int i = 0; i < nnv::kNumParams; ++i) parameters.addParameter(new NnvParameter(i));
    return kResultOk;
}

tresult PLUGIN_API Controller::setComponentState(IBStream* state) {
    if (!state) return kResultFalse;
    std::vector<uint8_t> bytes;
    Snapshot s;
    if (!readAll(state, bytes, kStateMaxBytes) || !decodeState(bytes.data(), bytes.size(), s)) return kResultFalse;
    // aligned with the processor's restoration; no edits are sent during restore
    for (int i = 0; i < nnv::kNumParams; ++i) setParamNormalized(nnv::desc(i).id, s.norm[static_cast<size_t>(i)]);
    sound_ = s.sound;
    space_ = keptSpace_ = s.space;
    ++stateSerial_;
    session.initial(s);
    return kResultOk;
}

// Controller-only UI section, same NNV1 framing with zero parameters. The UI section is 12 bytes (scale, last bank
// focus) that every reader understands, then an extension older readers skip (decodeState honours the section size):
// u32 flags (bit 0: reduced motion), u32 preset-name length, the name (UTF-8).
tresult PLUGIN_API Controller::setState(IBStream* state) {
    if (!state) return kResultFalse;
    std::vector<uint8_t> bytes;
    Snapshot s;
    if (!readAll(state, bytes, 4096) || !decodeState(bytes.data(), bytes.size(), s)) return kResultOk; // tolerate
    if (s.hasUi) ui = s.ui;
    // the extension: after the 12-byte header (16) + the section size (4) + scale and bank (12)
    const size_t ext = 16 + 4 + 12;
    auto get32 = [&](size_t p) {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(bytes[p + static_cast<size_t>(i)]) << (8 * i);
        return v;
    };
    if (bytes.size() >= ext + 8) {
        reducedMotion = (get32(ext) & 1u) != 0;
        const uint32_t n = get32(ext + 4);
        if (n <= 256 && bytes.size() >= ext + 8 + n) {
            const std::string name(reinterpret_cast<const char*>(bytes.data() + ext + 8), n);
            Snapshot cur;
            cur.norm = liveValues();
            cur.sound = sound_;
            cur.space = space_;
            const auto* e = presetStore().find(name);
            Snapshot stored;
            // the stored values of a known preset (for the edited mark), else the restored values themselves
            if (!(e && presetStore().load(name, stored))) stored = cur;
            stored.sound = sound_;   // a restored session keeps its sound: Revert must never migrate it
            if (sound_ != SoundMode::Space) stored.space = {};
            if (!name.empty()) session.loaded(name, stored);
        }
    }
    return kResultOk;
}

tresult PLUGIN_API Controller::getState(IBStream* state) {
    if (!state) return kResultFalse;
    const std::string name = session.currentName();
    const uint32_t uiSize = 12 + 8 + static_cast<uint32_t>(name.size());
    std::vector<uint8_t> b = {'N', 'N', 'V', '1', 1, 0, 0, 0, 0, 0, 0, 0};
    auto put32 = [&](uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i))); };
    put32(uiSize);
    uint64_t sc;
    std::memcpy(&sc, &ui.scale, 8);
    for (int i = 0; i < 8; ++i) b.push_back(static_cast<uint8_t>(sc >> (8 * i)));
    put32(ui.bankFocus);
    put32(reducedMotion ? 1u : 0u);
    put32(static_cast<uint32_t>(name.size()));
    b.insert(b.end(), name.begin(), name.end());
    int32 w = 0;
    return state->write(b.data(), static_cast<int32>(b.size()), &w);
}

// ---- presets ----------------------------------------------------------------------------------------------------
nnv::presets::Store& Controller::presetStore() {
    if (!store_) store_ = std::make_unique<nnv::presets::Store>(nnv::presets::defaultUserDir(), nnv::presets::defaultSettingsDir());
    return *store_;
}

std::array<double, nnv::kNumParams> Controller::liveValues() const {
    std::array<double, nnv::kNumParams> v{};
    for (int i = 0; i < nnv::kNumParams; ++i) v[static_cast<size_t>(i)] = const_cast<Controller*>(this)->getParamNormalized(nnv::desc(i).id);
    return v;
}

void Controller::applySnapshot(const Snapshot& s) {
    ++stateSerial_;
    if (s.sound == sound_ && s.space != space_) setSpace(s.space);   // heard as a short glide, the tape plays on
    if (s.sound != sound_) sendSound(s);   // first: the engine fades, takes the version and its values as one, fades back
    for (int i = 0; i < nnv::kNumParams; ++i) {
        const auto id = nnv::desc(i).id;
        if (id == nnv::kBypass) continue;   // bypass is never part of a preset
        const double v = s.norm[static_cast<size_t>(i)];
        if (getParamNormalized(id) == v) continue;
        beginEdit(id);
        setParamNormalized(id, v);
        performEdit(id, v);
        endEdit(id);
    }
}

void Controller::sendSound(const Snapshot& target) {
    Snapshot t = target;
    t.norm[static_cast<size_t>(paramIndex(kBypass))] = getParamNormalized(kBypass);   // bypass is not part of a sound
    sendBytes(kMsgSnapshot, t);
    sound_ = target.sound;
    space_ = target.space;
}

void Controller::sendBytes(const char* id, const Snapshot& s) {
    const auto bytes = encodeState(s);
    if (auto m = owned(allocateMessage())) {
        m->setMessageID(id);
        m->getAttributes()->setBinary("nnv1", bytes.data(), static_cast<uint32>(bytes.size()));
        sendMessage(m);
    }
    FUnknownPtr<IComponentHandler2> h2(getComponentHandler());
    if (h2) h2->setDirty(true);   // not a parameter, so the host must be told the project changed
}

void Controller::setSpace(const SpaceSettings& v) {
    if (sound_ != SoundMode::Space || !v.valid() || v == space_) return;
    space_ = v;
    Snapshot s;
    s.norm = liveValues();
    s.sound = sound_;
    s.space = v;
    sendBytes(kMsgSpace, s);
}

void Controller::setSoundMode(SoundMode m) {
    if (m == sound_) return;
    Snapshot s;
    s.norm = liveValues();
    s.sound = m;
    if (sound_ == SoundMode::Space) keptSpace_ = space_;   // switching back brings the settings back
    if (m == SoundMode::Space) s.space = keptSpace_;
    sendSound(s);
}

bool Controller::loadPreset(const std::string& name) {
    Snapshot s;
    if (!presetStore().load(name, s)) return false;
    applySnapshot(s);
    session.loaded(name, s);
    return true;
}

void Controller::stepPreset(int dir) { loadPreset(presetStore().neighbour(session.currentName(), dir)); }

void Controller::revertPreset() { applySnapshot(session.stored()); }

bool Controller::savePreset(const std::string& name, std::string& error) {
    Snapshot s;
    s.norm = liveValues();
    s.sound = sound_;
    s.space = space_;
    if (!presetStore().save(name, s, &error)) return false;
    session.loaded(name, s);
    return true;
}

bool Controller::renamePreset(const std::string& to, std::string& error) {
    const std::string from = session.currentName();
    if (!presetStore().rename(from, to, &error)) return false;
    session.loaded(to, session.stored());
    return true;
}

bool Controller::deletePreset() {
    const std::string name = session.currentName();
    const auto* e = presetStore().find(name);
    if (!e || e->factory) return false;
    if (!presetStore().remove(name)) return false;
    Snapshot cur;
    cur.norm = liveValues();
    cur.sound = sound_;
    cur.space = space_;
    session.loaded("Init", cur);   // the values stay; the deleted name is gone
    return true;
}

void Controller::selectSlot(int slot) {
    if (slot == session.activeSlot()) return;
    applySnapshot(session.switchTo(slot, liveValues(), sound_, space_));
}

void Controller::copySlot() { session.copy(liveValues(), sound_, space_); }

void Controller::pasteSlot() {
    if (auto s = session.paste()) applySnapshot(*s);
}

void Controller::toggleBypass() {
    const double v = bypassed() ? 0.0 : 1.0;   // one automation gesture
    beginEdit(nnv::kBypass);
    setParamNormalized(nnv::kBypass, v);
    performEdit(nnv::kBypass, v);
    endEdit(nnv::kBypass);
}

void Controller::showPresetFolder() {
    const auto dir = presetStore().userDir();
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
#if defined(_WIN32)
    ShellExecuteW(nullptr, L"open", dir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
#if defined(__APPLE__)
    const char* tool = "/usr/bin/open";
#else
    const char* tool = "xdg-open";
#endif
    const std::string path = dir.string();
    char* argv[] = {const_cast<char*>(tool), const_cast<char*>(path.c_str()), nullptr};
    pid_t pid;
    posix_spawnp(&pid, tool, nullptr, nullptr, argv, environ);   // not waited for: the file browser runs on its own
#endif
}

void PLUGIN_API Controller::onDataExchangeBlocksReceived(DataExchangeUserContextID, uint32 numBlocks, DataExchangeBlock* blocks, TBool) {
    if (numBlocks == 0 || blocks[numBlocks - 1].size < sizeof(nnv::Telemetry)) return;
    std::lock_guard<std::mutex> g(teleMx_);
    std::memcpy(&tele_, blocks[numBlocks - 1].data, sizeof(nnv::Telemetry));
    haveTele_ = true;
}

tresult PLUGIN_API Controller::notify(IMessage* message) {
    if (dxReceiver_.onMessage(message)) return kResultTrue;
    return EditControllerEx1::notify(message);
}

IPlugView* PLUGIN_API Controller::createView(FIDString name) {
#if NNV_WITH_EDITOR
    if (name && std::strcmp(name, ViewType::kEditor) == 0) return new Editor(this);
#else
    (void)name;
#endif
    return nullptr;
}

} // namespace nnv::vst
