// Drummed v0.0.12.16 · Build 77 · 2026-12-20 · Pre-Alpha
// IReaperHostApplication aus dem REAPER-SDK (sdk/reaper_vst3_interfaces.h, github.com/justinfrankel/reaper-sdk),
// gleich wie in JUCE examples/Plugins/extern/reaper_vst3_interfaces.h. IID dort geprueft (29.11.2026).
#include "ReaperHost.h"

#include <pluginterfaces/base/funknown.h>

namespace
{
    using namespace Steinberg;

    class IReaperHostApplication : public FUnknown   // available from IHostApplication in REAPER v5.02+
    {
    public:
        virtual void* PLUGIN_API getReaperApi (CStringA funcname) = 0;
        virtual void* PLUGIN_API getReaperParent (uint32 w) = 0;
        virtual void* PLUGIN_API reaperExtended (uint32 call, void* parm1, void* parm2, void* parm3) = 0;
        static const FUID iid;
    };

    DECLARE_CLASS_IID (IReaperHostApplication, 0x79655E36, 0x77EE4267, 0xA573FEF7, 0x4912C27C)
    DEF_CLASS_IID (IReaperHostApplication)
}

void Drummed::ReaperHost::setIHostApplication (Steinberg::FUnknown* host)
{
    if (host == nullptr)
        return;

    void* obj = nullptr;
    if (host->queryInterface (IReaperHostApplication::iid, &obj) != Steinberg::kResultOk || obj == nullptr)
        return;                                                   // kein Reaper

    auto* reaper = static_cast<IReaperHostApplication*> (obj);
    onPlay  = reinterpret_cast<void (*)()> (reaper->getReaperApi ("OnPlayButton"));
    onPause = reinterpret_cast<void (*)()> (reaper->getReaperApi ("OnPauseButton"));
    qnToTime      = reinterpret_cast<double (*) (void*, double)> (reaper->getReaperApi ("TimeMap2_QNToTime"));
    setEditCurPos = reinterpret_cast<void (*) (double, bool, bool)> (reaper->getReaperApi ("SetEditCurPos"));
    timeToQN      = reinterpret_cast<double (*) (void*, double)> (reaper->getReaperApi ("TimeMap2_timeToQN"));
    loopTimeRange = reinterpret_cast<void (*) (void*, bool, bool, double*, double*, bool)> (reaper->getReaperApi ("GetSet_LoopTimeRange2"));
    getSetRepeat  = reinterpret_cast<int (*) (int)> (reaper->getReaperApi ("GetSetRepeat"));
    formatTimestrPos = reinterpret_cast<void (*) (double, char*, int, int)> (reaper->getReaperApi ("format_timestr_pos"));
    onPlayEx       = reinterpret_cast<void (*) (void*)> (reaper->getReaperApi ("OnPlayButtonEx"));
    onPauseEx      = reinterpret_cast<void (*) (void*)> (reaper->getReaperApi ("OnPauseButtonEx"));
    setEditCurPos2 = reinterpret_cast<void (*) (void*, double, bool, bool)> (reaper->getReaperApi ("SetEditCurPos2"));
    getSetRepeatEx = reinterpret_cast<int (*) (void*, int)> (reaper->getReaperApi ("GetSetRepeatEx"));
    enumProjects   = reinterpret_cast<void* (*) (int, char*, int)> (reaper->getReaperApi ("EnumProjects"));
    app = reaper;
    countTempoMarkers = reinterpret_cast<int (*) (void*)> (reaper->getReaperApi ("CountTempoTimeSigMarkers"));
    getTempoMarker = reinterpret_cast<bool (*) (void*, int, double*, int*, double*, double*, int*, int*, bool*)> (reaper->getReaperApi ("GetTempoTimeSigMarker"));
    measureInfo = reinterpret_cast<double (*) (void*, int, double*, double*, int*, int*, double*)> (reaper->getReaperApi ("TimeMap_GetMeasureInfo"));
    // Kein release(): wie im JUCE-Beispiel (ReaperEmbeddedViewPluginDemo); das Objekt gehoert Reaper und lebt so lange wie Reaper
}

// Projekt dieser Instanz (getReaperParent: 1 = Spur, 2 = Take, 3 = Projekt). Jedes Mal frisch, weil das FX beim Laden
// erst spaeter einer Spur zugeordnet ist und zwischen Projekten verschoben werden kann
void* Drummed::ReaperHost::project() const
{
    return app != nullptr ? static_cast<IReaperHostApplication*> (app)->getReaperParent (3) : nullptr;
}
