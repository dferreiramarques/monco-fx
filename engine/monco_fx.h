/* monco-fx engine: C API.
 *
 * A host (Kerf through WebAssembly, a plugin, a test tool) asks for the catalogue, creates pedal
 * instances by id, sets parameters by index (the order in the catalogue) and processes mono buffers
 * in place. Chaining pedals is the host's job: run each enabled pedal over the same buffer, in order.
 *
 * Pedals marked "offline" in the catalogue analyse the whole buffer they get, so give them the whole
 * slice in one mfx_process() call (after mfx_reset()).
 *
 * Tails: a pedal can keep sounding after its input ends (a reverb). Before processing a pedal, ask
 * mfx_tail_samples() and append that many zeros to the buffer; the pedals after it get the longer
 * buffer too, so the tail goes through the rest of the chain.
 */
#ifndef MONCO_FX_H
#define MONCO_FX_H

#ifdef __cplusplus
extern "C" {
#endif

#define MFX_API_VERSION 3

typedef struct mfx_pedal mfx_pedal;

/* Engine version, e.g. "0.1.0". */
const char* mfx_version(void);
/* MFX_API_VERSION the engine was built with. */
int mfx_api_version(void);

/* JSON catalogue of every pedal:
 * {"engine":"0.1.0","api":1,"pedals":[{"id","name","fullName","group","color","description","offline",
 *   "params":[{"id","name","min","max","default","step","unit","kind":"knob|enum|toggle","labels":[..],"hidden"}]}]}
 * The string is owned by the engine and stays valid. */
const char* mfx_catalog_json(void);

/* New instance of pedal `id` at `sampleRate`, parameters at their defaults. NULL if the id is unknown. */
mfx_pedal* mfx_create(const char* id, double sampleRate);
void mfx_destroy(mfx_pedal* p);

int   mfx_param_count(const mfx_pedal* p);
/* Values outside the parameter's range are clamped. */
void  mfx_set_param(mfx_pedal* p, int index, float value);
float mfx_get_param(const mfx_pedal* p, int index);

void mfx_set_sample_rate(mfx_pedal* p, double sampleRate);
/* Clears filters, delay lines and envelopes (start of a new slice). */
void mfx_reset(mfx_pedal* p);
/* Mono, in place. */
void mfx_process(mfx_pedal* p, float* buf, int frames);
/* Samples to append before this pedal so its tail fits (0 = none), for the current parameters
 * and sample rate. Added in API 2. */
int mfx_tail_samples(const mfx_pedal* p);
/* Streaming mode (1) for live signals in blocks of any size, as in a plugin; 0 (the default) is the
 * slice mode above. Offline pedals get a running version (Comp: running RMS; Reverb: delay lines and
 * a partitioned convolution, the diffuse tail 256 samples later, no peak normalisation); the others
 * are the same in both modes. Tails then come out of later mfx_process() calls by themselves.
 * May allocate: call it outside the audio thread. Added in API 3. */
void mfx_set_streaming(mfx_pedal* p, int on);

#ifdef __cplusplus
}
#endif
#endif
