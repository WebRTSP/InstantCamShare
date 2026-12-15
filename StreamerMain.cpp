#include "StreamerMain.h"

#include <string>

#include <gst/gst.h>

#include "CxxPtr/GlibPtr.h"

#include "Log.h"


namespace
{
    enum {
        RECONNECT_INTERVAL = 5,
    };

    struct Context {
        Config config;
        NotificationCallback messageCallback;
    };
    thread_local Context* streamContext = nullptr;

    thread_local GMainContext* mainContext = nullptr;
    thread_local std::thread streamThread;
    thread_local GMainLoop* streamLoop = nullptr;

    void AddIdle(
        GSourceFunc function,
        gpointer data,
        GDestroyNotify notify)
    {
        GSource* source = g_idle_source_new();
        g_source_set_callback(
            source,
            function,
            data,
            notify);
        g_source_attach(source, ::mainContext);
        g_source_unref(source);
    }

    GSource* addSecondsTimeout(
        guint interval,
        GSourceFunc function,
        gpointer data,
        GDestroyNotify notify)
    {
        GSource* source = g_timeout_source_new_seconds(interval);
        g_source_set_callback(
            source,
            function,
            data,
            notify);
        g_source_attach(source, ::mainContext);

        return source;
    }

    void PostQuit()
    {
        GSource* source = g_idle_source_new();
        g_source_set_callback(
            source,
            [] (gpointer) -> gboolean {
                assert(::streamLoop);
                if(::streamLoop)
                    g_main_loop_quit(::streamLoop);
                return G_SOURCE_REMOVE;
            },
            nullptr,
            nullptr);
        g_source_attach(source, ::mainContext);
        g_source_unref(source);
    }
}

/*
void PostConfigChanges(std::unique_ptr<ConfigChanges>&& changes)
{
    typedef std::tuple<std::unique_ptr<ConfigChanges>> Data;

    AddIdle(
        [] (gpointer userData) -> gboolean {
            Data& data = *static_cast<Data*>(userData);
            assert(::streamContext);
            if(::streamContext) {
                ConfigChanged(::streamContext, std::get<0>(data));
            }
            return G_SOURCE_REMOVE;
        },
        new Data(std::move(changes)),
        [] (gpointer userData) {
            delete static_cast<Data*>(userData);
        });
}
*/

int StreamerMain(
    const Config& config,
    const NotificationCallback& messageCallback,
    GMainContext* mainContext)
{
    Context context { config, messageCallback };
    ::streamContext = &context;

    gst_init(nullptr, nullptr);

    if(!mainContext) {
        mainContext = g_main_context_new();
    } else {
        g_main_context_ref(mainContext);
    }

    ::mainContext = mainContext;
    g_main_context_push_thread_default(mainContext);

    GMainLoopPtr loopPtr(g_main_loop_new(mainContext, false));
    ::streamLoop = loopPtr.get();

    g_main_loop_run(::streamLoop);
    ::streamLoop = nullptr;

    g_main_context_pop_thread_default(mainContext);
    ::mainContext = nullptr;
    g_main_context_unref(mainContext);

    ::streamContext = nullptr;

    return 0;
}

void StartStreamerThread(
    const Config& config,
    const NotificationCallback& messageCallback)
{
    if(::mainContext || ::streamThread.joinable())
        return;

    ::mainContext = g_main_context_new();

    std::thread thread(StreamerMain,
        config,
        messageCallback,
        ::mainContext);

    ::streamThread.swap(thread);
}

void StopStreamerThread()
{
    if(!::mainContext || !::streamThread.joinable())
        return;

    PostQuit();
    ::streamThread.join();

    g_main_context_unref(::mainContext);
    ::mainContext = nullptr;
}
