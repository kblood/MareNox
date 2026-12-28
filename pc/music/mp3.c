/* mp3.c: the bridge from music.c to dr_mp3 (pc/music/dr_mp3.h, public domain or MIT-0; its licence text is at the end of that
 * file and in pc/music/LICENSE-dr_mp3.txt). dr_mp3 is compiled here, alone, with the flags of build.py for third-party code. */
#include <stdlib.h>
#define DR_MP3_IMPLEMENTATION
#include "music/dr_mp3.h"
#include "music/mp3.h"

struct Mp3 {
    drmp3 d;
};

Mp3 *mp3_open(const char *path)
{
    Mp3 *m = (Mp3 *)malloc(sizeof *m);
    if (!m) return 0;
    if (!drmp3_init_file(&m->d, path, NULL)) {
        free(m);
        return 0;
    }
    return m;
}

void mp3_close(Mp3 *m)
{
    if (!m) return;
    drmp3_uninit(&m->d);
    free(m);
}

long mp3_rate(const Mp3 *m) { return (long)m->d.sampleRate; }

int mp3_channels(const Mp3 *m) { return (int)m->d.channels; }

long mp3_read(Mp3 *m, short *out, long frames)
{
    return (long)drmp3_read_pcm_frames_s16(&m->d, (drmp3_uint64)frames, (drmp3_int16 *)out);
}

int mp3_seek(Mp3 *m, long frame) { return drmp3_seek_to_pcm_frame(&m->d, (drmp3_uint64)frame) ? 1 : 0; }

long mp3_size(void) { return (long)sizeof(Mp3); }
