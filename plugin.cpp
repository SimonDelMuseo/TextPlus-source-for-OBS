#include <obs-module.h>

#include <QApplication>

#include "text-source.hpp"

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE("Text+", "en-US")

bool obs_module_load(void)
{
    blog(LOG_INFO, "[Text+] Loaded");

    if (!QApplication::instance()) {
        int argc = 0;
        char **argv = nullptr;
        new QApplication(argc, argv);
    }
    text_source_register();
    return true;
}

void obs_module_unload(void)
{
    blog(LOG_INFO, "[Text+] Unloaded");
}
