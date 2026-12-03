/* platform.h — X11 fullscreen/windowed display + ALSA low-latency playback + master clock. */
#pragma once
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <alsa/asoundlib.h>
#include <pthread.h>
#include <time.h>
#include <unistd.h>
#include <string.h>

static Display *x_dpy;
static Window x_win;
static Atom x_wm_del;
static int g_W = 1920, g_H = 1080;
#ifdef HALOCLINE_DEV
static int g_windowed = 0, g_headless = 0;
#else
#define g_windowed 0
#define g_headless 0
#endif
static int g_quit = 0, g_paused = 0, g_resized = 0;

static double now_sec(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}

static void sleep_ms(int ms) {
  struct timespec ts = { ms / 1000, (ms % 1000) * 1000000L };
  nanosleep(&ts, 0);
}

static void platform_init(void) {
  if (g_headless) return;
  x_dpy = XOpenDisplay(0);
#ifdef HALOCLINE_DEV
  if (!x_dpy) { fprintf(stderr, "Cannot open X display\n"); _exit(1); }
#else
  if (!x_dpy) _exit(1);
#endif
  int scr = DefaultScreen(x_dpy);
  XSetWindowAttributes swa;
  memset(&swa, 0, sizeof swa);
  swa.event_mask = KeyPressMask | StructureNotifyMask;
  swa.background_pixel = BlackPixel(x_dpy, scr);
  x_win = XCreateWindow(x_dpy, RootWindow(x_dpy, scr), 0, 0, g_W, g_H, 0,
                        CopyFromParent, InputOutput, CopyFromParent,
                        CWEventMask | CWBorderPixel | CWBackPixel, &swa);
  XStoreName(x_dpy, x_win, "HALOCLINE");
  if (g_windowed) {
    XSizeHints *sh = XAllocSizeHints();
    sh->flags = PMinSize | PMaxSize;
    sh->min_width = sh->max_width = g_W;
    sh->min_height = sh->max_height = g_H;
    XSetWMNormalHints(x_dpy, x_win, sh);
    XFree(sh);
  }
  x_wm_del = XInternAtom(x_dpy, "WM_DELETE_WINDOW", 0);
  XSetWMProtocols(x_dpy, x_win, &x_wm_del, 1);
  if (!g_windowed) {
    static char z[8];
    XColor c; memset(&c, 0, sizeof c);
    Pixmap pm = XCreateBitmapFromData(x_dpy, x_win, z, 8, 8);
    XDefineCursor(x_dpy, x_win, XCreatePixmapCursor(x_dpy, pm, pm, &c, &c, 0, 0));
  }
  XMapWindow(x_dpy, x_win);
  XEvent e;
  do {
    XNextEvent(x_dpy, &e);
    if (e.type == ConfigureNotify) { g_W = e.xconfigure.width; g_H = e.xconfigure.height; }
  } while (e.type != MapNotify);
  if (!g_windowed) {
    XEvent fe; memset(&fe, 0, sizeof fe);
    fe.type = ClientMessage;
    fe.xclient.window = x_win;
    fe.xclient.message_type = XInternAtom(x_dpy, "_NET_WM_STATE", 0);
    fe.xclient.format = 32;
    fe.xclient.data.l[0] = 1;
    fe.xclient.data.l[1] = XInternAtom(x_dpy, "_NET_WM_STATE_FULLSCREEN", 0);
    fe.xclient.data.l[3] = 1;
    XSendEvent(x_dpy, RootWindow(x_dpy, scr), False, SubstructureRedirectMask | SubstructureNotifyMask, &fe);
    XFlush(x_dpy);
    double t0 = now_sec();
    int w0 = g_W, h0 = g_H;
    while (now_sec() - t0 < 1.0 && g_W == w0 && g_H == h0) {
      if (XPending(x_dpy)) {
        XNextEvent(x_dpy, &e);
        if (e.type == ConfigureNotify) { g_W = e.xconfigure.width; g_H = e.xconfigure.height; }
      } else sleep_ms(5);
    }
  }
}

/* ---- ALSA playback thread & sample-accurate master clock ---- */
static snd_pcm_t *a_pcm;
static pthread_t a_thr;
static int a_have = 0;
static volatile int a_seq = 0, a_cur = 0, a_seek = -1;
static volatile double a_pos = 0, a_stamp = 0;
static double a_clk0 = 0, a_pacc = 0, a_pat = 0, a_last = 0;

static void *audio_thread_fn(void *arg) {
  static short sil[2048];
  (void)arg;
  while (!g_quit) {
#ifdef HALOCLINE_DEV
    if (a_seek >= 0) {
      snd_pcm_drop(a_pcm);
      snd_pcm_prepare(a_pcm);
      a_cur = a_seek;
      a_seq++; __sync_synchronize();
      a_pos = (double)a_cur / AUDIO_SR;
      a_stamp = now_sec();
      __sync_synchronize(); a_seq++;
      a_seek = -1;
    }
#endif
    int n = 1024;
    snd_pcm_sframes_t r;
    if (g_paused || a_cur >= AUDIO_NFR) {
      r = snd_pcm_writei(a_pcm, sil, n);
    } else {
      if (a_cur + n > AUDIO_NFR) n = AUDIO_NFR - a_cur;
      r = snd_pcm_writei(a_pcm, audio_pcm16 + 2 * a_cur, n);
      if (r > 0) a_cur += (int)r;
    }
    if (r < 0) { snd_pcm_recover(a_pcm, (int)r, 1); continue; }
    snd_pcm_sframes_t del = 0;
    if (snd_pcm_delay(a_pcm, &del) < 0) del = 0;
    a_seq++; __sync_synchronize();
    a_pos = (double)(a_cur - del) / AUDIO_SR;
    a_stamp = now_sec();
    __sync_synchronize(); a_seq++;
  }
  return 0;
}

static void audio_start(double from_sec) {
  a_cur = (int)(from_sec * AUDIO_SR);
  a_pos = from_sec;
  a_stamp = now_sec();
  a_clk0 = now_sec() - from_sec;
  a_last = from_sec;
  if (g_headless || getenv("HALOCLINE_NOAUDIO")) return;
  if (snd_pcm_open(&a_pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0) return;
  if (snd_pcm_set_params(a_pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, AUDIO_SR, 1, 60000) < 0) {
    snd_pcm_close(a_pcm);
    return;
  }
  a_have = 1;
  pthread_create(&a_thr, 0, audio_thread_fn, 0);
}

static double audio_time(void) {
  double t;
  if (a_have) {
    int s; double p, st;
    do { s = a_seq; __sync_synchronize(); p = a_pos; st = a_stamp; __sync_synchronize(); } while ((s & 1) || s != a_seq);
    t = g_paused ? p : p + (now_sec() - st);
  } else {
    t = (g_paused ? a_pat : now_sec()) - a_clk0 - a_pacc;
  }
  if (!g_paused && t < a_last) t = a_last;
  a_last = t;
  return t;
}

static void audio_pause(int p) {
  if (a_have) return;
  if (p) a_pat = now_sec();
  else a_pacc += now_sec() - a_pat;
}

#ifdef HALOCLINE_DEV
static void audio_seek(double s) {
  if (s < 0) s = 0;
  a_last = s;
  if (a_have) {
    a_seek = (int)(s * AUDIO_SR);
    while (a_seek >= 0) sleep_ms(1);
  } else {
    a_clk0 = now_sec() - s;
    a_pacc = 0;
    if (g_paused) a_pat = now_sec();
  }
}
#endif

static void platform_poll(double *seek_delta) {
  if (g_headless || !x_dpy) return;
  while (XPending(x_dpy)) {
    XEvent e; XNextEvent(x_dpy, &e);
    if (e.type == ClientMessage && (Atom)e.xclient.data.l[0] == x_wm_del) g_quit = 1;
    else if (e.type == ConfigureNotify && (e.xconfigure.width != g_W || e.xconfigure.height != g_H)) {
      g_W = e.xconfigure.width; g_H = e.xconfigure.height; g_resized = 1;
    } else if (e.type == KeyPress) {
      KeySym ks = XLookupKeysym(&e.xkey, 0);
      if (ks == XK_Escape || ks == XK_q) g_quit = 1;
      else if (ks == XK_space) { g_paused = !g_paused; audio_pause(g_paused); }
#ifdef HALOCLINE_DEV
      else if (ks == XK_Right && seek_delta) *seek_delta += 5.0;
      else if (ks == XK_Left && seek_delta) *seek_delta -= 5.0;
#endif
    }
  }
}

static void platform_quit(void) {
  g_quit = 1;
  if (a_have) { pthread_join(a_thr, 0); snd_pcm_drop(a_pcm); snd_pcm_close(a_pcm); a_have = 0; }
}
