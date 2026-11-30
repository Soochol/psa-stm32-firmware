"""Host test: step response of v_IMU_AccelTilt_Update (the production function).

Run: python3 tests/test_tilt_step.py. No target board required.

The function, its typedef and its constants are cut out of icm42670p_platform.c and
compiled unchanged. Input is a 1 g accel vector sampled at 100 Hz (the IMU cycle
period, timItv=10 ms), held at 0 deg until the LPF has anchored its reference, then
stepped to 45 deg. The measured quantity is what f_IMU_Get_AccelTilt_{X,Y} would
return (tilt - ref), i.e. the value the ESP32 sees, and the time until it first
exceeds 35 deg. Both tilt planes are exercised.

This is the filter's own latency only. Sensor read latency (imuUpdateTick -
imuCycleStartTick in the STAT perf block) and UART transport are not included.
"""
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SANITY_LIMIT_MS = 2000

def function(source, signature):
    start = source.index(signature + '{')
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

src = (ROOT / 'ICM42670P/platform/src/icm42670p_platform.c').read_text()
typedef = src[src.index('typedef struct {\n\tfloat tilt_x_deg;'):src.index('} x_AccelTilt_t;') + len('} x_AccelTilt_t;')]
consts = src[src.index('const static float f_accel_sensitivity'):
             src.index('static const float kAccelTiltRadToDeg')]
consts += 'static const float kAccelTiltRadToDeg = 180.0f / 3.14159265358979323846f;\n'
func = function(src, 'static void v_IMU_AccelTilt_Update(int16_t* pi16_imu, x_AccelTilt_t* p_tilt)')

prog = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
''' + typedef + '\n' + consts + '\n' + func + r'''

#define PERIOD_MS 10
#define LSB_PER_G 16384.0f

/* plane 0 = tilt_x (atan2(-az,-ax)), plane 1 = tilt_y (atan2(az,ay)) */
static void pose(int plane, float deg, int16_t* raw){
    float r = deg * 3.14159265358979323846f / 180.0f;
    float ax = 0, ay = 0, az = sinf(r);
    if(plane == 0){ ax = -cosf(r); az = -sinf(r); }
    else          { ay =  cosf(r); }
    raw[0] = (int16_t)lrintf(ax * LSB_PER_G);
    raw[1] = (int16_t)lrintf(ay * LSB_PER_G);
    raw[2] = (int16_t)lrintf(az * LSB_PER_G);
}

int main(void){
    for(int plane = 0; plane < 2; plane++){
        x_AccelTilt_t t = {0};
        int16_t raw[3];
        pose(plane, 0.0f, raw);
        for(int i = 0; i < 100; i++) v_IMU_AccelTilt_Update(raw, &t);
        if(!t.ref_set){ printf("FAIL ref not set\n"); return 1; }
        pose(plane, 45.0f, raw);
        int k = 0;
        float out = 0;
        for(k = 1; k <= 1000; k++){
            v_IMU_AccelTilt_Update(raw, &t);
            out = plane == 0 ? t.tilt_x_deg - t.ref_x : t.tilt_y_deg - t.ref_y;
            if(out > 35.0f) break;
        }
        if(k > 1000){ printf("FAIL never crossed 35 deg\n"); return 1; }
        printf("plane=%c samples=%d out=%.2f deg step_to_35deg_ms=%d (first sample at t=0: %d)\n",
               plane == 0 ? 'x' : 'y', k, out, k * PERIOD_MS, (k - 1) * PERIOD_MS);
    }
    return 0;
}
'''

with tempfile.TemporaryDirectory(prefix='psa-tilt-') as d:
    exe = str(Path(d) / 'test')
    subprocess.run(['cc', '-std=c11', '-Wall', '-Wextra', '-Wno-old-style-declaration', '-x', 'c', '-', '-o', exe, '-lm'],
                   input=prog, text=True, check=True)
    out = subprocess.run([exe], check=True, capture_output=True, text=True).stdout
print(out, end='')
for line in out.splitlines():
    ms = int(line.split('step_to_35deg_ms=')[1].split()[0])
    assert 0 < ms < SANITY_LIMIT_MS, line
print('OK')
