#ifndef DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_INFO_H_INCLUDED
#define DISTRHO_PLUGIN_BRAND   "monco"
#define DISTRHO_PLUGIN_NAME    "Pedalboard"
#define DISTRHO_PLUGIN_URI     "https://monco.io/plugins/pedalboard"
#define DISTRHO_PLUGIN_CLAP_ID "io.monco.pedalboard"
#define DISTRHO_PLUGIN_BRAND_ID  Monc
#define DISTRHO_PLUGIN_UNIQUE_ID PdBd
#define DISTRHO_PLUGIN_HAS_UI        1
#define DISTRHO_UI_USE_NANOVG        1
#define DISTRHO_UI_USER_RESIZABLE    0
#define DISTRHO_UI_DEFAULT_WIDTH     1180
#define DISTRHO_UI_DEFAULT_HEIGHT    420
#define DISTRHO_PLUGIN_IS_RT_SAFE    1
#define DISTRHO_PLUGIN_WANT_STATE    1
#define DISTRHO_PLUGIN_WANT_PARAMETER_VALUE_CHANGE_REQUEST 1
#define DISTRHO_PLUGIN_WANT_DIRECT_ACCESS 1   // the UI shows the controller's state (ControllerStatus.hpp)   // the footswitch controller changes parameters
#define DISTRHO_PLUGIN_NUM_INPUTS    2
#define DISTRHO_PLUGIN_NUM_OUTPUTS   2
#define DISTRHO_PLUGIN_VST3_CATEGORIES "Fx|Distortion|Dynamics|Reverb"
#define DISTRHO_PLUGIN_CLAP_FEATURES   "audio-effect", "multi-effects", "stereo"
#endif
