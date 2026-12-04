/* platform.h — Compact X11 fullscreen display + ALSA playback + master clock + pthread par_for. */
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
static int g_W = 1920, g_H = 1080;
#ifdef HALOCLINE_DEV
static Atom x_wm_del;
static int g_windowed = 0, g_headless = 0, g_paused = 0;
#else
#define g_windowed 0
#define g_headless 0
#define g_paused   0
#endif
static int g_quit = 0, g_resized = 0;

static double now_sec(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}

#ifdef HALOCLINE_SHIP
static struct {
  Display *(*OpenDisplay)(const char *);
  Window (*CreateWindow)(Display *, Window, int, int, unsigned, unsigned, unsigned, int, unsigned, Visual *, unsigned long, XSetWindowAttributes *);
  int (*MapWindow)(Display *, Window);
  int (*NextEvent)(Display *, XEvent *);
  Atom (*InternAtom)(Display *, const char *, Bool);
  Status (*SendEvent)(Display *, Window, Bool, long, XEvent *);
  int (*Flush)(Display *);
  int (*Pending)(Display *);
  int (*WarpPointer)(Display *, Window, Window, int, int, unsigned, unsigned, int, int);
  KeySym (*LookupKeysym)(XKeyEvent *, int);
} x11;
static struct {
  int (*open)(snd_pcm_t **, const char *, snd_pcm_stream_t, int);
  int (*set_params)(snd_pcm_t *, snd_pcm_format_t, snd_pcm_access_t, unsigned, unsigned, int, unsigned);
  snd_pcm_sframes_t (*writei)(snd_pcm_t *, const void *, snd_pcm_uframes_t);
  int (*recover)(snd_pcm_t *, int, int);
  int (*delay)(snd_pcm_t *, snd_pcm_sframes_t *);
} alsa;
#define XOpenDisplay       x11.OpenDisplay
#define XCreateWindow      x11.CreateWindow
#define XMapWindow         x11.MapWindow
#define XNextEvent         x11.NextEvent
#define XInternAtom        x11.InternAtom
#define XSendEvent         x11.SendEvent
#define XFlush             x11.Flush
#define XPending           x11.Pending
#define XWarpPointer       x11.WarpPointer
#define XLookupKeysym      x11.LookupKeysym
#define snd_pcm_open       alsa.open
#define snd_pcm_set_params alsa.set_params
#define snd_pcm_writei     alsa.writei
#define snd_pcm_recover    alsa.recover
#define snd_pcm_delay      alsa.delay
#endif

static void platform_init(void) {
  if (g_headless) return;
#ifdef HALOCLINE_SHIP
  static const char xnames[] =
    "XOpenDisplay\0XCreateWindow\0XMapWindow\0XNextEvent\0XInternAtom\0"
    "XSendEvent\0XFlush\0XPending\0XWarpPointer\0XLookupKeysym\0";
  dl_load_tbl("libX11.so.6", xnames, (void **)&x11);
#endif
  x_dpy = XOpenDisplay(0);
#ifdef HALOCLINE_DEV
  if (!x_dpy) { fprintf(stderr, "Cannot open X display\n"); _exit(1); }
#else
  if (!x_dpy) _exit(1);
#endif
  int scr = DefaultScreen(x_dpy);
  Window root = RootWindow(x_dpy, scr);
  static XSetWindowAttributes swa;
  swa.event_mask = KeyPressMask | StructureNotifyMask;
  swa.background_pixel = BlackPixel(x_dpy, scr);
  x_win = XCreateWindow(x_dpy, root, 0, 0, (unsigned)g_W, (unsigned)g_H, 0,
                        CopyFromParent, InputOutput, CopyFromParent,
                        CWEventMask | CWBorderPixel | CWBackPixel, &swa);
#ifdef HALOCLINE_DEV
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
#endif
#ifdef HALOCLINE_DEV
  if (!g_windowed) {
    static char z[8];
    static XColor c;
    Pixmap pm = XCreateBitmapFromData(x_dpy, x_win, z, 8, 8);
    XDefineCursor(x_dpy, x_win, XCreatePixmapCursor(x_dpy, pm, pm, &c, &c, 0, 0));
  }
#endif
  XMapWindow(x_dpy, x_win);
  XEvent e;
  do {
    XNextEvent(x_dpy, &e);
    if (e.type == ConfigureNotify) { g_W = e.xconfigure.width; g_H = e.xconfigure.height; }
  } while (e.type != MapNotify);
  if (!g_windowed) {
    static XEvent fe;
    fe.type = ClientMessage;
    fe.xclient.window = x_win;
    fe.xclient.message_type = XInternAtom(x_dpy, "_NET_WM_STATE", 0);
    fe.xclient.format = 32;
    fe.xclient.data.l[0] = 1;
    fe.xclient.data.l[1] = (long)XInternAtom(x_dpy, "_NET_WM_STATE_FULLSCREEN", 0);
    fe.xclient.data.l[3] = 1;
    XSendEvent(x_dpy, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &fe);
    XFlush(x_dpy);
    double t0 = now_sec();
    int w0 = g_W, h0 = g_H;
    static const struct timespec ts5 = { 0, 5000000L };
    while (now_sec() - t0 < 1.0 && g_W == w0 && g_H == h0) {
      if (XPending(x_dpy)) {
        XNextEvent(x_dpy, &e);
        if (e.type == ConfigureNotify) { g_W = e.xconfigure.width; g_H = e.xconfigure.height; }
      } else nanosleep(&ts5, 0);
    }
#ifndef HALOCLINE_DEV
    XWarpPointer(x_dpy, 0, x_win, 0, 0, 0, 0, g_W, g_H);
#endif
  }
}

/* ---- ALSA playback thread & sample-accurate master clock ---- */
static snd_pcm_t *a_pcm;
static pthread_t a_thr;
static int a_have = 0;
static volatile int a_seq = 0, a_cur = 0;
static volatile double a_pos = 0, a_stamp = 0;
static double a_clk0 = 0, a_last = 0;
#ifdef HALOCLINE_DEV
static volatile int a_seek = -1;
static double a_pacc = 0, a_pat = 0;
#endif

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
      r = snd_pcm_writei(a_pcm, sil, (snd_pcm_uframes_t)n);
    } else {
      if (a_cur + n > AUDIO_NFR) n = AUDIO_NFR - a_cur;
      r = snd_pcm_writei(a_pcm, audio_pcm16 + 2 * a_cur, (snd_pcm_uframes_t)n);
    }
    if (r < 0) { snd_pcm_recover(a_pcm, (int)r, 1); continue; }
    if (!g_paused) a_cur += (int)r;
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
  double t0 = now_sec();
#ifdef HALOCLINE_DEV
  a_cur = (int)(from_sec * AUDIO_SR);
  a_pos = from_sec;
  a_clk0 = t0 - from_sec;
  a_last = from_sec;
#else
  (void)from_sec;
  a_clk0 = t0;
#endif
  a_stamp = t0;
#ifdef HALOCLINE_DEV
  if (g_headless || getenv("HALOCLINE_NOAUDIO")) return;
#else
  static const char anames[] =
    "snd_pcm_open\0snd_pcm_set_params\0snd_pcm_writei\0snd_pcm_recover\0snd_pcm_delay\0";
  dl_load_tbl("libasound.so.2", anames, (void **)&alsa);
#endif
  if (snd_pcm_open(&a_pcm, "default", SND_PCM_STREAM_PLAYBACK, 0) < 0) return;
  if (snd_pcm_set_params(a_pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, AUDIO_SR, 1, 60000) < 0) return;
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
#ifdef HALOCLINE_DEV
    t = (g_paused ? a_pat : now_sec()) - a_clk0 - a_pacc;
#else
    t = now_sec() - a_clk0;
#endif
  }
  if (!g_paused && t < a_last) t = a_last;
  return (a_last = t);
}

#ifdef HALOCLINE_DEV
static void audio_pause(int p) {
  if (a_have) return;
  if (p) a_pat = now_sec();
  else a_pacc += now_sec() - a_pat;
}

static void audio_seek(double s) {
  if (s < 0) s = 0;
  a_last = s;
  if (a_have) {
    a_seek = (int)(s * AUDIO_SR);
    static const struct timespec ts1 = { 0, 1000000L };
    while (a_seek >= 0) nanosleep(&ts1, 0);
  } else {
    a_clk0 = now_sec() - s;
    a_pacc = 0;
    if (g_paused) a_pat = now_sec();
  }
}
#endif

static void platform_poll(double *seek_delta) {
  (void)seek_delta;
  if (g_headless || !x_dpy) return;
  while (XPending(x_dpy)) {
    XEvent e; XNextEvent(x_dpy, &e);
#ifdef HALOCLINE_DEV
    if (e.type == ClientMessage && (Atom)e.xclient.data.l[0] == x_wm_del) g_quit = 1;
    else
#endif
    if (e.type == ConfigureNotify && (e.xconfigure.width != g_W || e.xconfigure.height != g_H)) {
      g_W = e.xconfigure.width; g_H = e.xconfigure.height; g_resized = 1;
    } else if (e.type == KeyPress) {
      KeySym ks = XLookupKeysym(&e.xkey, 0);
      if (ks == XK_Escape || ks == XK_q) g_quit = 1;
#ifdef HALOCLINE_DEV
      else if (ks == XK_space) { g_paused = !g_paused; audio_pause(g_paused); }
      else if (ks == XK_Right && seek_delta) *seek_delta += 5.0;
      else if (ks == XK_Left && seek_delta) *seek_delta -= 5.0;
#endif
    }
  }
}

#ifdef HALOCLINE_DEV
static void platform_quit(void) {
  g_quit = 1;
  if (a_have) { pthread_join(a_thr, 0); snd_pcm_drop(a_pcm); snd_pcm_close(a_pcm); a_have = 0; }
}
#else
#define platform_quit() ((void)0)
#endif
