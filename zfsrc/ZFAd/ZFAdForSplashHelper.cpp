#include "ZFAdForSplashHelper.h"

ZF_NAMESPACE_GLOBAL_BEGIN

zfclassNotPOD _ZFP_ZFAdForSplashHelperPrivate {
public:
    zfclassLikePOD Cfg {
    public:
        zfstring implName;
        zfstring appId;
        zfstring adId;
        zfstring systemName;
        zfstring localeId;
        zfstring localeLangId;
    };
public:
    ZFCoreArray<Cfg> cfgList;
    zfautoT<ZFAdForSplash> impl; // current impl, may be null
    zfindex index; // next index to try, may exceed cfgList
    ZFCoreArray<ZFListener> onLoadStopList;
    zftimet loadStartTime; // zftimetInvalid when not loading

    zfweakT<ZFUIRootWindow> window;
    zfobj<ZFObject> observerOwner;
    zfbool started;
    zfbool showing;

    zfbool loadingViewShowFlag;
    zfuint loadingViewManualShowFlag;
    zfautoT<ZFUIWindow> loadingViewWindow;
    zfautoT<ZFTimer> loadingViewWindowHideDelay;

    zftimet silentDurationBegin; // last time has showed ad
    zfauto attachObserverOwner; // not null if attached

public:
    _ZFP_ZFAdForSplashHelperPrivate(void)
    : cfgList()
    , impl()
    , index(0)
    , onLoadStopList()
    , loadStartTime(zftimetInvalid())
    , window()
    , observerOwner()
    , started(zffalse)
    , showing(zffalse)
    , loadingViewShowFlag(zffalse)
    , loadingViewManualShowFlag(0)
    , loadingViewWindow()
    , loadingViewWindowHideDelay()
    , silentDurationBegin(zftimetInvalid())
    , attachObserverOwner()
    {
    }
public:
    void loadingViewUpdate(ZF_IN ZFAdForSplashHelper *owner) {
        if(this->loadingViewWindowHideDelay) {
            this->loadingViewWindowHideDelay->stop();
            this->loadingViewWindowHideDelay = zfnull;
        }
        if(this->loadingViewShowFlag || this->loadingViewManualShowFlag > 0) {
            if(this->loadingViewWindow == zfnull) {
                this->_loadingViewShowImpl(owner);
            }
        }
        else {
            if(this->loadingViewWindow != zfnull) {
                this->_loadingViewHideImpl(owner);
            }
        }
    }
private:
    void _loadingViewShowImpl(ZF_IN ZFAdForSplashHelper *owner) {
        this->loadingViewWindow = zfobj<ZFUIWindow>(owner->window());
        this->loadingViewWindow->viewId("ZFAdForSplashLoadingView");
        this->loadingViewWindow->bgColor(ZFUIColorCreateRGB(0x000000));
        this->loadingViewWindow->windowLevel(ZFUIWindowLevelOverlay() - 1);
        if(owner->loadingView()) {
            owner->loadingView()->removeFromParent();
            this->loadingViewWindow->child(owner->loadingView())
                ->c_safeAreaAdapt(zffalse)
                ->c_sizeFill()
                ;
        }
        this->loadingViewWindow->show();
    }
    void _loadingViewHideImpl(ZF_IN ZFAdForSplashHelper *owner) {
        if(this->loadingViewWindowHideDelay) {
            this->loadingViewWindowHideDelay->stop();
            this->loadingViewWindowHideDelay = zfnull;
        }
        ZFLISTENER_1(loadingViewWindowOnDelayHide
                , zfweakT<ZFAdForSplashHelper>, owner
                ) {
            if(owner->loadingView()) {
                owner->loadingView()->removeFromParent();
            }
            if(owner->d->loadingViewWindow) {
                owner->d->loadingViewWindow->hide();
                owner->d->loadingViewWindow = zfnull;
            }
        } ZFLISTENER_END()
        this->loadingViewWindowHideDelay = ZFTimerOnce(500, loadingViewWindowOnDelayHide);
    }
};

// ============================================================
ZFOBJECT_REGISTER(ZFAdForSplashHelper)

ZFEVENT_REGISTER(ZFAdForSplashHelper, AdOnCheck)

ZFMETHOD_DEFINE_1(ZFAdForSplashHelper, zfautoT<ZFAdForSplashHelper>, instance
        , ZFMP_IN_OPT(ZFUIRootWindow *, window, zfnull)
        ) {
    if(window == zfnull) {
        window = ZFUIRootWindow::mainWindow();
    }
    zfautoT<zfself> ret = window->objectTag("_ZFP_ZFAdForSplashHelper_instance");
    if(!ret) {
        ret = zfobj<zfself>();
        ret->d->window = window;
        window->objectTag("_ZFP_ZFAdForSplashHelper_instance", ret);
    }
    return ret;
}

ZFMETHOD_DEFINE_6(ZFAdForSplashHelper, ZFAdForSplashHelper *, cfg
        , ZFMP_IN(const zfstring &, implName)
        , ZFMP_IN(const zfstring &, appId)
        , ZFMP_IN(const zfstring &, adId)
        , ZFMP_IN_OPT(const zfstring &, systemName, zfnull)
        , ZFMP_IN_OPT(const zfstring &, localeId, zfnull)
        , ZFMP_IN_OPT(const zfstring &, localeLangId, zfnull)
        ) {
    if(zffalse
            || !implName
            || !appId
            || !adId
            ) {
        return this;
    }
    _ZFP_ZFAdForSplashHelperPrivate::Cfg cfg;
    cfg.implName = implName;
    cfg.appId = appId;
    cfg.adId = adId;
    cfg.systemName = systemName;
    cfg.localeId = localeId;
    cfg.localeLangId = localeLangId;
    d->cfgList.add(cfg);
    return this;
}

ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, zfanyT<ZFUIRootWindow>, window) {
    return d->window ? d->window.get() : ZFUIRootWindow::mainWindow();
}

ZFMETHOD_DEFINE_1(ZFAdForSplashHelper, zfautoT<ZFTaskId>, load
        , ZFMP_IN_OPT(const ZFListener &, onLoadStop, zfnull)
        ) {
    if(d->loadStartTime == zftimetInvalid() && this->loaded()) {
        if(onLoadStop) {
            onLoadStop.execute(ZFArgs()
                    .sender(this)
                    .param0(zfobj<v_ZFResultType>(v_ZFResultType::e_Success))
                    .param1(zfobj<v_zfstring>())
                    );
        }
        return zfnull;
    }
    zfweakT<zfself> owner = this;
    zfobj<ZFTaskIdBasic> taskId;
    ZFLISTENER_2(stopImpl
            , zfweakT<zfself>, owner
            , ZFListener, onLoadStop
            ) {
        if(onLoadStop) {
            ZFCoreArrayRemoveElement(owner->d->onLoadStopList, onLoadStop);
        }
    } ZFLISTENER_END()
    taskId->stopImpl(stopImpl);
    if(onLoadStop) {
        d->onLoadStopList.add(onLoadStop);
    }
    if(d->loadStartTime != zftimetInvalid()) {
        return taskId;
    }
    d->loadStartTime = ZFTime::currentTime();
    zfobjRetain(this); // retain by load
    d->index = 0;

    zfclassNotPOD _Impl {
    public:
        static void tryNext(ZF_IN zfself *owner) {
            if(owner->d->index >= owner->d->cfgList.count()) {
                _stop(owner, zfobj<v_ZFResultType>(v_ZFResultType::e_Fail), zfobj<v_zfstring>("no valid impl"));
                return;
            }
            if(owner->timeout() != zftimetInvalid()
                    && ZFTime::currentTime() - owner->d->loadStartTime >= owner->timeout()
                    ) {
                _stop(owner, zfobj<v_ZFResultType>(v_ZFResultType::e_Fail), zfobj<v_zfstring>("load timeout"));
                return;
            }

            _ZFP_ZFAdForSplashHelperPrivate::Cfg const &cfg = owner->d->cfgList[(owner->d->index)++];
            zfbool valid = zffalse;
            do {
                if(cfg.systemName) {
                    zfstring systemName = ZFEnvInfo::systemName();
                    if(systemName && !ZFRegExpMatch(systemName, cfg.systemName)) {
                        break;
                    }
                }

                if(cfg.localeId) {
                    zfstring localeId = ZFEnvInfo::localeId();
                    if(localeId && !ZFRegExpMatch(localeId, cfg.localeId)) {
                        break;
                    }
                }

                if(cfg.localeLangId) {
                    zfstring localeLangId = ZFEnvInfo::localeLangId();
                    if(localeLangId && !ZFRegExpMatch(localeLangId, cfg.localeLangId)) {
                        break;
                    }
                }

                valid = zftrue;
            } while(zffalse);
            if(!valid) {
                tryNext(owner);
                return;
            }

            zfobj<ZFAdForSplash> impl;
            owner->d->impl = impl;
            zfweakT<zfself> weakOwner = owner;
            ZFLISTENER_1(implOnLoadStop
                    , zfweakT<zfself>, weakOwner
                    ) {
                if(!weakOwner) {return;}
                v_ZFResultType *resultType = zfargs.param0();
                switch(resultType->zfv()) {
                    case v_ZFResultType::e_Fail:
                        tryNext(weakOwner);
                        break;
                    case v_ZFResultType::e_Success:
                    default:
                        _stop(weakOwner, zfargs.param0(), zfargs.param1());
                        break;
                }
            } ZFLISTENER_END()
            impl->setup(cfg.implName, cfg.appId, cfg.adId);
            impl->load(implOnLoadStop);
        }
    private:
        static void _stop(
                ZF_IN zfself *owner
                , ZF_IN v_ZFResultType *resultType
                , ZF_IN v_zfstring *errorHint
                ) {
            owner->d->index = 0;
            owner->d->loadStartTime = zftimetInvalid();
            owner->observerNotify(ZFAdForSplash::E_AdOnLoadStop(), ZFArgs().param0(resultType).param1(errorHint));

            ZFCoreArray<ZFListener> onLoadStopList;
            onLoadStopList.swap(owner->d->onLoadStopList);
            ZFArgs zfargs;
            zfargs
                .sender(owner)
                .param0(resultType)
                .param1(errorHint)
                ;
            for(zfindex i = 0; i < onLoadStopList.count(); ++i) {
                onLoadStopList[i].execute(zfargs);
            }
            zfobjRelease(owner); // retain by load
        }
    };
    _Impl::tryNext(this);

    return taskId->stopImpl() ? taskId : zfnull;
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, zfbool, loaded) {
    return d->impl && d->impl->loaded();
}

ZFMETHOD_DEFINE_1(ZFAdForSplashHelper, void, start
        , ZFMP_IN_OPT(const ZFListener &, onStop, zfnull)
        ) {
    if(d->started) {
        return;
    }
    d->started = zftrue;
    zfobjRetain(this); // retain by start
    d->loadingViewShowFlag = zftrue;
    d->loadingViewUpdate(this);
    this->observerNotify(ZFAdForSplash::E_AdOnStart(), ZFArgs().param0(this->window()));

    zfself *owner = this;
    ZFLISTENER_2(onLoadStop
            , zfweakT<zfself>, owner
            , ZFListener, onStop
            ) {
        v_ZFResultType *resultType = zfargs.param0();
        if(owner == zfnull || owner->d->impl == zfnull
                || resultType == zfnull
                || resultType->zfv() != v_ZFResultType::e_Success
                ) {
            if(resultType == zfnull) {
                zfargs.param0(zfobj<v_ZFResultType>(v_ZFResultType::e_Fail));
            }
            if(zfargs.param1() == zfnull) {
                zfargs.param1(zfobj<v_zfstring>("unknown error"));
            }
            owner->d->started = zffalse;
            owner->d->loadingViewShowFlag = zffalse;
            owner->d->loadingViewUpdate(owner);
            onStop.execute(zfargs);
            owner->observerNotify(ZFAdForSplash::E_AdOnStop(), ZFArgs().paramInit(zfargs));
            zfobjRelease(owner); // retain by start
            return;
        }

        ZFLISTENER_1(AdOnDisplay
                , zfweakT<zfself>, owner
                ) {
            if(!owner) {return;}
            owner->d->showing = zftrue;
            owner->d->loadingViewShowFlag = zffalse;
            owner->d->loadingViewUpdate(owner);
            owner->observerNotify(ZFAdForSplash::E_AdOnDisplay(), ZFArgs().paramInit(zfargs));
        } ZFLISTENER_END()

        ZFLISTENER_1(AdOnClick
                , zfweakT<zfself>, owner
                ) {
            if(!owner) {return;}
            owner->observerNotify(ZFAdForSplash::E_AdOnClick(), ZFArgs().paramInit(zfargs));
        } ZFLISTENER_END()

        ZFLISTENER_2(AdOnStop
                , zfweakT<zfself>, owner
                , ZFListener, onStop
                ) {
            if(!owner) {return;}
            owner->d->started = zffalse;
            owner->d->showing = zffalse;
            owner->d->loadingViewShowFlag = zffalse;
            owner->d->loadingViewUpdate(owner);
            ZFObserverGroupRemove(owner->d->observerOwner);
            owner->observerNotify(ZFAdForSplash::E_AdOnStop(), ZFArgs().paramInit(zfargs));
            onStop.execute(ZFArgs()
                    .sender(owner)
                    .param0(zfargs.param0())
                    .param1(zfargs.param1())
                    );
            zfobjRelease(owner); // retain by start
        } ZFLISTENER_END()

        ZFObserverGroup(owner->d->observerOwner, owner->d->impl)
            .observerAdd(ZFAdForSplash::E_AdOnDisplay(), AdOnDisplay)
            .observerAdd(ZFAdForSplash::E_AdOnClick(), AdOnClick)
            .observerAdd(ZFAdForSplash::E_AdOnStop(), AdOnStop)
            ;
        owner->d->impl->start();
    } ZFLISTENER_END()
    this->load(onLoadStop);
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, zfbool, started) {
    return d->started;
}

void ZFAdForSplashHelper::objectOnInit(void) {
    zfsuper::objectOnInit();
    d = zfpoolNew(_ZFP_ZFAdForSplashHelperPrivate);

    ZFLISTENER(onLoad) {
        zfindex count = zfindexMax();
        zfstring countStr = ZFState::instance()->get("ZFAdForSplashHelper_skipCount");
        if(countStr) {
            zfindexFromStringT(count, countStr);
        }
        ZFState::instance()->set("ZFAdForSplashHelper_skipCount", zfindexToString(++count));
    } ZFLISTENER_END()
    ZFState::instance()->onLoad(onLoad);
}
void ZFAdForSplashHelper::objectOnDealloc(void) {
    zfpoolDelete(d);
    zfsuper::objectOnDealloc();
}

// ============================================================
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, void, attach) {
    zfauto holder = this;
    this->detach();

    d->attachObserverOwner = zfobj<ZFObject>();
    zfobjRetain(this); // retain by attach
    zfself *owner = this;
    ZFLISTENER_1(checkStart
            , zfweakT<zfself>, owner
            ) {
        zftimet curTime = ZFTime::currentTime();
        if(zftrue
                && ZFState::instance()->ready()
                && owner->attached()
                && !owner->d->showing
                && !owner->skipped()
                && (zffalse
                    || owner->d->silentDurationBegin == zftimetInvalid()
                    || curTime - owner->d->silentDurationBegin > owner->silentDuration()
                    )) {
            {
                ZFArgs zfargs;
                zfargs.result(zfobj<v_zfbool>(zftrue));
                owner->observerNotify(zfself::E_AdOnCheck(), zfargs);
                v_zfbool *shouldStart = zfargs.result();
                if(!shouldStart || !shouldStart->zfv) {
                    return;
                }
            }
            owner->d->silentDurationBegin = curTime;
            owner->start();
        }
    } ZFLISTENER_END()
    ZFObserverGroup(d->attachObserverOwner, this->window())
        .observerAdd(ZFUIRootWindow::E_WindowOnResume(), checkStart)
        ;
    if(!ZFState::instance()->ready()) {
        ZFLISTENER_1(onReady
                , ZFListener, checkStart
                ) {
            checkStart.execute();
        } ZFLISTENER_END()
        ZFState::instance()->load(checkStart);
    }
    if(this->window()->windowResumed()
            && ZFState::instance()->ready()
            ) {
        checkStart.execute();
    }
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, void, detach) {
    if(d->attachObserverOwner) {
        ZFObserverGroupRemove(d->attachObserverOwner);
        d->attachObserverOwner = zfnull;
        zfobjRelease(this); // retain by attach
    }
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, zfbool, attached) {
    return d->attachObserverOwner;
}

// ============================================================
ZFMETHOD_DEFINE_2(ZFAdForSplashHelper, void, loadingIcon
        , ZFMP_IN(ZFUIImage *, icon)
        , ZFMP_IN_OPT(ZFUIColor, bgColor, ZFUIColorCreateRGB(0x000000))
        ) {
    zfobj<ZFUIView> container;
    container->bgColor(bgColor);
    this->loadingView(container);

    zfobj<ZFUIImageView> view;
    container->child(view)->alignCenter();
    view->image(icon);

    zfobj<ZFAniQueue> ani;
    ZFLISTENER_1(onUpdate
            , zfautoT<ZFAnimation>, ani
            ) {
        ZFUIView *owner = zfargs.sender();
        if(owner->viewTreeInWindow()) {
            if(!ani->started()) {
                ani->target(owner);
                ani->start();
            }
        }
        else {
            if(ani->started()) {
                ani->stop();
            }
        }
    } ZFLISTENER_END()
    view->observerAdd(ZFUIView::E_ViewTreeInWindowOnUpdate(), onUpdate);

    zftimet dOffset = 800;
    zftimet dScale = 80;
    zffloat offset = 48;
    zffloat scale = 0.2f;
    ani->loop(zfindexMax());
    ani
        ->c_child(ZFAni("translateY", zfobj<v_zffloat>(0), zfobj<v_zffloat>(-offset))->c_curve(zfobj<ZFCurveEaseOut>())->c_duration(dOffset))
        ->c_child(ZFAni("translateY", zfobj<v_zffloat>(-offset), zfobj<v_zffloat>(0))->c_curve(zfobj<ZFCurveEaseIn>())->c_duration(dOffset))
        ->c_child(zfobj<ZFAniGroup>()
                ->c_child(ZFAni("scaleX", zfobj<v_zffloat>(1), zfobj<v_zffloat>(1 + scale)))
                ->c_child(ZFAni("scaleY", zfobj<v_zffloat>(1), zfobj<v_zffloat>(1 - scale)))
                ->c_duration(dScale)
                )
        ->c_child(zfobj<ZFAniGroup>()
                ->c_child(ZFAni("scaleX", zfobj<v_zffloat>(1 + scale), zfobj<v_zffloat>(1)))
                ->c_child(ZFAni("scaleY", zfobj<v_zffloat>(1 - scale), zfobj<v_zffloat>(1)))
                ->c_duration(dScale)
                )
        ;
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, void, loadingViewShow) {
    ++(d->loadingViewManualShowFlag);
    d->loadingViewUpdate(this);
}
ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, void, loadingViewHide) {
    --(d->loadingViewManualShowFlag);
    d->loadingViewUpdate(this);
}

ZFMETHOD_DEFINE_0(ZFAdForSplashHelper, zfbool, skipped) {
    if(this->skipCount() != 0) {
        zfindex count = zfindexMax();
        zfstring countStr = ZFState::instance()->get("ZFAdForSplashHelper_skipCount");
        if(countStr) {
            zfindexFromStringT(count, countStr);
        }
        return (count < this->skipCount());
    }
    else {
        return zffalse;
    }
}

// ============================================================
ZFMETHOD_FUNC_DEFINE_2(zfautoT<ZFTask>, ZFAdForSplashTask
        , ZFMP_IN_OPT(ZFAdForSplashHelper *, ad, zfnull)
        , ZFMP_IN_OPT(zfbool, finishWhenDisplay, zftrue)
        ) {
    if(!ad) {
        ad = ZFAdForSplashHelper::instance();
    }
    zfobj<ZFObject> observerHolder;

    ZFLISTENER_3(onStart
            , zfauto, observerHolder
            , zfautoT<ZFAdForSplashHelper>, ad
            , zfbool, finishWhenDisplay
            ) {
        ZFTask *ownerTask = zfargs.sender();
        ad->attach();
        if(ad->window()->windowResumed() && !ad->started()) {
            ownerTask->notifySuccess();
            return;
        }
        ZFLISTENER_1(adOnStop
                , zfweakT<ZFTask>, ownerTask
                ) {
            if(ownerTask) {
                ownerTask->notifySuccess();
            }
        } ZFLISTENER_END()
        ZFObserverGroup(observerHolder, ad)
            .observerAdd(ZFAdForSplash::E_AdOnDisplay(), finishWhenDisplay ? adOnStop : ZFCallback())
            .observerAdd(ZFAdForSplash::E_AdOnStop(), adOnStop)
            ;
    } ZFLISTENER_END()

    ZFLISTENER_1(onStop
            , zfauto, observerHolder
            ) {
        ZFObserverGroupRemove(observerHolder);
    } ZFLISTENER_END()

    zfobj<ZFTask> task;
    task->observerAdd(ZFTask::E_TaskOnStart(), onStart);
    task->observerAdd(ZFTask::E_TaskOnStop(), onStop);
    return task;
}
ZFMETHOD_FUNC_DEFINE_1(zfautoT<ZFTask>, ZFAdForSplashLoadingShowTask
        , ZFMP_IN_OPT(ZFAdForSplashHelper *, ad, zfnull)
        ) {
    if(!ad) {
        ad = ZFAdForSplashHelper::instance();
    }
    ZFLISTENER_1(onStart
            , zfautoT<ZFAdForSplashHelper>, ad
            ) {
        ad->loadingViewShow();
        ZFTask *ownerTask = zfargs.sender();
        ownerTask->notifySuccess();
    } ZFLISTENER_END()
    zfobj<ZFTask> task;
    task->observerAdd(ZFTask::E_TaskOnStart(), onStart);
    return task;
}
ZFMETHOD_FUNC_DEFINE_1(zfautoT<ZFTask>, ZFAdForSplashLoadingHideTask
        , ZFMP_IN_OPT(ZFAdForSplashHelper *, ad, zfnull)
        ) {
    if(!ad) {
        ad = ZFAdForSplashHelper::instance();
    }
    ZFLISTENER_1(onStart
            , zfautoT<ZFAdForSplashHelper>, ad
            ) {
        ad->loadingViewHide();
        ZFTask *ownerTask = zfargs.sender();
        ownerTask->notifySuccess();
    } ZFLISTENER_END()
    zfobj<ZFTask> task;
    task->observerAdd(ZFTask::E_TaskOnStart(), onStart);
    return task;
}

ZF_NAMESPACE_GLOBAL_END

