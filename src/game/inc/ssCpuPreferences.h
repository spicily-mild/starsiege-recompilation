#ifndef _SS_CPU_PREFERENCES_H_
#define _SS_CPU_PREFERENCES_H_

// Original: fourteen twelve-byte rows, copied as 42 DWORDs.
struct SSCpuPreferenceRow
{
   int cpuClass;                  // First column returned to the connection delegate.
   int upperBoundMhz;             // Second-column bound used by the measured-MHz lookup.
   int preferenceScriptMhz;       // N in the selected prefs<N>.cs script name.
};

#define SS_CPU_MEASUREMENT_WINDOW_MS 500UL
#define SS_CPU_FALLBACK_ESTIMATE_MHZ 166.0f

#define SS_CPU_PREFERENCE_ROWS_INITIALIZER { \
   {  60,  66, 133 }, {  90,  94, 133 }, { 100, 110, 133 }, { 120, 125, 133 }, \
   { 133, 140, 133 }, { 166, 172, 166 }, { 200, 210, 200 }, { 233, 240, 233 }, \
   { 266, 280, 266 }, { 300, 310, 300 }, { 333, 340, 333 }, { 350, 355, 333 }, \
   { 400, 450, 333 }, {   0,   0,   0 } \
}
// the options screen's slider rows (defined in ssCpuPreferences.cpp, read by HudDlgPrefPopUp::onAdd).
struct SSPreferenceSlider
{
   int         label;             // string tag of the slider's caption
   const char *variable;          // the console variable the slider is bound to
   float       minimum, initial, maximum;
};
#define SS_PREFERENCE_SLIDER_COUNT 8
extern const SSPreferenceSlider gSsPreferenceSliders[ SS_PREFERENCE_SLIDER_COUNT ];

void __fastcall writePreferenceGuarded( float *outMeasuredMhz, int *outCpuClass,
                                        int *outPreferenceScriptMhz,
                                        unsigned char *outMeasurementSucceeded );

void loadModule( const char *in_pName );

#endif
