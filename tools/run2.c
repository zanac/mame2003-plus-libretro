/* run2: minimal headless libretro frontend for regression tests.
   run2 CORE.so GAME.zip SYSTEMDIR FRAMES OUTDIR "opt=val;opt=val" "shot,frames" "frame:retroid:len;..." [P2 presses]
   - writes OUTDIR/fNNNNNN.ppm for the listed frames
   - env WAV=file : raw 16-bit stereo dump (with a 44-byte WAV header)
   - env SSAVE=frame, SLOAD=frame : serialize at SSAVE, unserialize at SLOAD (round trip test)
   - env SFILE=path with SSAVE alone: the state is also written to the file; with SLOAD and SAT=frame: a new
     process loads at SLOAD the file saved at frame SAT by another run
   presses use RETRO_DEVICE_ID_JOYPAD ids on port 0 (2 select/coin, 3 start, 0 B, 8 A, 4 up, 5 down, 6 left, 7 right) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <dlfcn.h>
#include <sys/stat.h>
#include "libretro.h"

static const char *sysdir, *outdir, *opts;
static unsigned fmt = RETRO_PIXEL_FORMAT_0RGB1555;
static const void *lastfb; static unsigned lw, lh; static size_t lpitch;
static FILE *wav; static long wavframes;
static int frame;
struct press { int start, id, len, port; };
static struct press presses[512]; static int npresses;

static void logcb(enum retro_log_level l, const char *f, ...)
{ va_list a; va_start(a, f); if (l >= RETRO_LOG_WARN) vfprintf(stderr, f, a); va_end(a); }

static struct { char key[96]; char val[64]; } defs[256]; static int ndefs;
static bool env(unsigned cmd, void *data)
{
	switch (cmd)
	{
	case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
	case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
	case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
		*(const char **)data = sysdir; return true;
	case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: fmt = *(unsigned *)data; return true;
	case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((struct retro_log_callback *)data)->log = logcb; return true;
	case RETRO_ENVIRONMENT_GET_VARIABLE:
	{
		struct retro_variable *v = data; static char buf[256];
		const char *p = opts; size_t kl = strlen(v->key);
		v->value = NULL;
		while (p && *p)
		{
			if (!strncmp(p, v->key, kl) && p[kl] == '=')
			{
				const char *e = strchr(p, ';'); size_t n = e ? (size_t)(e - p - kl - 1) : strlen(p + kl + 1);
				if (n > 255) n = 255;
				memcpy(buf, p + kl + 1, n); buf[n] = 0; v->value = buf; return true;
			}
			p = strchr(p, ';'); if (p) p++;
		}
		{ int i; for (i = 0; i < ndefs; i++) if (!strcmp(defs[i].key, v->key)) { v->value = defs[i].val; return true; } }
		return false;
	}
	case RETRO_ENVIRONMENT_SET_VARIABLES:
	{
		/* a real frontend answers with the default (first) value of each option */
		const struct retro_variable *v = data;
		for (ndefs = 0; v && v->key && ndefs < 256; v++, ndefs++)
		{
			const char *d = strchr(v->value, ';'); size_t n;
			d = d ? d + 1 : v->value; while (*d == ' ') d++;
			n = strcspn(d, "|"); if (n > 63) n = 63;
			snprintf(defs[ndefs].key, sizeof defs[ndefs].key, "%s", v->key);
			memcpy(defs[ndefs].val, d, n); defs[ndefs].val[n] = 0;
		}
		return true;
	}
	case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool *)data = false; return true;
	case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool *)data = true; return true;
	default: return false;
	}
}

static void video(const void *d, unsigned w, unsigned h, size_t p) { if (d) { lastfb = d; lw = w; lh = h; lpitch = p; } }
static void audio(int16_t l, int16_t r) { if (wav) { int16_t s[2]; s[0] = l; s[1] = r; fwrite(s, 2, 2, wav); wavframes++; } }
static size_t audiob(const int16_t *d, size_t n) { if (wav) { fwrite(d, 4, n, wav); wavframes += n; } return n; }
static void poll(void) {}
static int16_t input(unsigned port, unsigned dev, unsigned idx, unsigned id)
{
	int i;
	if (dev != RETRO_DEVICE_JOYPAD) return 0;
	for (i = 0; i < npresses; i++)
		if (presses[i].port == (int)port && presses[i].id == (int)id && frame >= presses[i].start && frame < presses[i].start + presses[i].len)
			return 1;
	return 0;
}

static void shot(void)
{
	char name[512]; FILE *f; unsigned x, y;
	if (!lastfb) return;
	snprintf(name, sizeof name, "%s/f%06d.ppm", outdir, frame);
	f = fopen(name, "wb"); if (!f) return;
	fprintf(f, "P6\n%u %u\n255\n", lw, lh);
	for (y = 0; y < lh; y++)
	{
		const unsigned char *row = (const unsigned char *)lastfb + y * lpitch;
		for (x = 0; x < lw; x++)
		{
			unsigned char rgb[3];
			if (fmt == RETRO_PIXEL_FORMAT_XRGB8888) { unsigned v = ((const unsigned *)row)[x]; rgb[0] = v >> 16; rgb[1] = v >> 8; rgb[2] = v; }
			else if (fmt == RETRO_PIXEL_FORMAT_RGB565) { unsigned v = ((const unsigned short *)row)[x]; rgb[0] = (v >> 11) << 3; rgb[1] = ((v >> 5) & 63) << 2; rgb[2] = (v & 31) << 3; }
			else { unsigned v = ((const unsigned short *)row)[x]; rgb[0] = ((v >> 10) & 31) << 3; rgb[1] = ((v >> 5) & 31) << 3; rgb[2] = (v & 31) << 3; }
			fwrite(rgb, 1, 3, f);
		}
	}
	fclose(f);
}

static void parse_presses(const char *s, int port)
{
	while (s && *s && npresses < 512)
	{
		int a, b, c;
		if (sscanf(s, "%d:%d:%d", &a, &b, &c) == 3) { presses[npresses].start = a; presses[npresses].id = b; presses[npresses].len = c; presses[npresses].port = port; npresses++; }
		s = strchr(s, ';'); if (s) s++;
	}
}

#define SYM(n) n = dlsym(h, #n); if (!n) { fprintf(stderr, "missing %s\n", #n); return 2; }

int main(int argc, char **argv)
{
	void *h; int frames, shots[256], nshots = 0, i;
	struct retro_game_info gi; struct retro_system_av_info av;
	void (*retro_init)(void), (*retro_deinit)(void), (*retro_run)(void), (*retro_unload_game)(void);
	void (*retro_set_environment)(retro_environment_t), (*retro_set_video_refresh)(retro_video_refresh_t);
	void (*retro_set_audio_sample)(retro_audio_sample_t), (*retro_set_audio_sample_batch)(retro_audio_sample_batch_t);
	void (*retro_set_input_poll)(retro_input_poll_t), (*retro_set_input_state)(retro_input_state_t);
	bool (*retro_load_game)(const struct retro_game_info *);
	void (*retro_get_system_av_info)(struct retro_system_av_info *);
	size_t (*retro_serialize_size)(void); bool (*retro_serialize)(void *, size_t), (*retro_unserialize)(const void *, size_t);
	int ssave = getenv("SSAVE") ? atoi(getenv("SSAVE")) : -1, sload = getenv("SLOAD") ? atoi(getenv("SLOAD")) : -1;
	void *state = NULL; size_t statesize = 0;

	if (argc < 8) { fprintf(stderr, "usage: run2 core game sysdir frames outdir opts shots presses [p2presses]\n"); return 1; }
	sysdir = argv[3]; frames = atoi(argv[4]); outdir = argv[5]; opts = argv[6];
	{ const char *s = argv[7]; while (s && *s && nshots < 256) { shots[nshots++] = atoi(s); s = strchr(s, ','); if (s) s++; } }
	parse_presses(argv[8], 0);
	if (argc > 9) parse_presses(argv[9], 1);
	mkdir(outdir, 0755);

	h = dlopen(argv[1], RTLD_NOW); if (!h) { fprintf(stderr, "%s\n", dlerror()); return 2; }
	SYM(retro_init) SYM(retro_deinit) SYM(retro_run) SYM(retro_unload_game) SYM(retro_set_environment) SYM(retro_set_video_refresh)
	SYM(retro_set_audio_sample) SYM(retro_set_audio_sample_batch) SYM(retro_set_input_poll) SYM(retro_set_input_state)
	SYM(retro_load_game) SYM(retro_get_system_av_info) SYM(retro_serialize_size) SYM(retro_serialize) SYM(retro_unserialize)

	retro_set_environment(env); retro_init();
	retro_set_video_refresh(video); retro_set_audio_sample(audio); retro_set_audio_sample_batch(audiob);
	retro_set_input_poll(poll); retro_set_input_state(input);
	memset(&gi, 0, sizeof gi); gi.path = argv[2];
	if (!retro_load_game(&gi)) { fprintf(stderr, "load_game failed\n"); return 3; }
	retro_get_system_av_info(&av);
	fprintf(stderr, "av %ux%u fps %.4f rate %.1f\n", av.geometry.base_width, av.geometry.base_height, av.timing.fps, av.timing.sample_rate);
	if (getenv("WAV")) { char hdr[44]; wav = fopen(getenv("WAV"), "wb"); memset(hdr, 0, 44); if (wav) fwrite(hdr, 1, 44, wav); }

	for (frame = 1; frame <= frames; frame++)
	{
		retro_run();
		for (i = 0; i < nshots; i++) if (shots[i] == frame) shot();
		if (frame == ssave)
		{
			statesize = retro_serialize_size(); state = malloc(statesize ? statesize : 1);
			fprintf(stderr, "serialize %lu ok=%d\n", (unsigned long)statesize, (int)retro_serialize(state, statesize));
			if (getenv("SFILE") && sload < 0) { FILE *sf = fopen(getenv("SFILE"), "wb"); if (sf) { fwrite(state, 1, statesize, sf); fclose(sf); } }
		}
		/* SFILE with SLOAD and SAT: load at frame SLOAD, in this new process, a state saved at frame SAT by another run */
		if (frame == sload && !state && getenv("SFILE") && getenv("SAT"))
		{
			FILE *sf = fopen(getenv("SFILE"), "rb");
			statesize = retro_serialize_size(); state = malloc(statesize ? statesize : 1);
			if (sf) { size_t n = fread(state, 1, statesize, sf); fclose(sf); fprintf(stderr, "read %lu of %lu\n", (unsigned long)n, (unsigned long)statesize); }
			ssave = atoi(getenv("SAT"));
		}
		if (frame == sload && state)
		{
			fprintf(stderr, "unserialize ok=%d\n", (int)retro_unserialize(state, statesize));
			frame = ssave;	/* replay from the saved frame: shots after it are overwritten */
			sload = -1;
		}
	}
	if (wav)
	{
		unsigned rate = (unsigned)(av.timing.sample_rate + 0.5), bytes = (unsigned)(wavframes * 4), v; unsigned short s;
		fseek(wav, 0, SEEK_SET); fwrite("RIFF", 1, 4, wav); v = bytes + 36; fwrite(&v, 4, 1, wav); fwrite("WAVEfmt ", 1, 8, wav);
		v = 16; fwrite(&v, 4, 1, wav); s = 1; fwrite(&s, 2, 1, wav); s = 2; fwrite(&s, 2, 1, wav); fwrite(&rate, 4, 1, wav);
		v = rate * 4; fwrite(&v, 4, 1, wav); s = 4; fwrite(&s, 2, 1, wav); s = 16; fwrite(&s, 2, 1, wav); fwrite("data", 1, 4, wav); fwrite(&bytes, 4, 1, wav);
		fclose(wav);
	}
	retro_unload_game(); retro_deinit();
	return 0;
}
