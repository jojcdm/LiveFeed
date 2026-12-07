# LIVE FEED - list audio impulses (1 ms resolution) in a time window, with the matching video frame.
# python -I bwc_audio_window.py audio.wav start_s end_s fps
import sys
import numpy as np
from scipy.io import wavfile
sr, x = wavfile.read(sys.argv[1]); x = x.astype(np.float32) / 32768
a, b, fps = float(sys.argv[2]), float(sys.argv[3]), float(sys.argv[4])
seg = x[int(a * sr):int(b * sr)]
hop = sr // 1000
m = len(seg) // hop
pk = np.abs(seg[:m * hop].reshape(m, hop)).max(1)
env = np.convolve(pk, np.ones(30) / 30, "same")
last = -100
for i in range(5, m - 5):
    if pk[i] > 0.3 and pk[i] > 4 * pk[max(0, i-8):i-2].max() and i - last > 40:
        last = i
        t = a + i / 1000
        # level 50/150/300 ms later relative to impulse: AGC ducking / ringing
        lv = [pk[min(m-1, i+k):min(m, i+k+20)].max() / pk[i] for k in (50, 150, 300)]
        print(f"t={t:8.3f}s frame {t*fps:8.1f}  peak {pk[i]:.2f}  after 50/150/300 ms: {lv[0]:.2f} {lv[1]:.2f} {lv[2]:.2f}")
