// dsp suona|registra frequenza canali [secondi]  (PCM 16 bit su stdin/stdout)
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/soundcard.h>
#include <unistd.h>
int main(int c, char **v) {
  int rec = v[1][0] == 'r', f = open("/dev/dsp", rec ? O_RDONLY : O_WRONLY), fmt = AFMT_S16_LE, ch = atoi(v[3]), r = atoi(v[2]); static char b[4096]; int n;
  if (f < 0) return perror("dsp"), 1;
  if (ioctl(f, SNDCTL_DSP_SETFMT, &fmt) || ioctl(f, SNDCTL_DSP_CHANNELS, &ch) || ioctl(f, SNDCTL_DSP_SPEED, &r)) return perror("ioctl"), 1;
  fprintf(stderr, "fmt %d canali %d hz %d\n", fmt, ch, r);
  if (rec) { long t = atof(v[4]) * r * ch * 2; while (t > 0 && (n = read(f, b, sizeof b)) > 0) { fwrite(b, 1, n, stdout); t -= n; } if (n < 0) perror("read"); }
  else { while ((n = read(0, b, sizeof b)) > 0) if (write(f, b, n) < 0) return perror("write"), 1; ioctl(f, SNDCTL_DSP_SYNC, 0); }
  return close(f);
}
