#include "olivia.h"
#ifdef OLIVIA_UI
#include "hud.h"
#endif

enum { QUARTER = ENGINE_TICK_HZ, TURN = 4 * QUARTER, ELEVATION_LIMIT = QUARTER * 75 / 90 };

#ifdef OLIVIA_PBR
enum { FRAME_FLOATS = 20, LAYOUT = 2 };
#else
enum { FRAME_FLOATS = 16, LAYOUT = 1 };
#endif

typedef struct game {
    double fraction;
    unsigned pending;
    int azimuth, elevation;
    float transform[FRAME_FLOATS];
} game;

// sin(i * pi / 240), including both endpoints. Wasm links without libm.
static const float quarter_sine[] = {
    0.000000000f, 0.013089596f, 0.026176948f, 0.039259816f, 0.052335956f,
    0.065403129f, 0.078459096f, 0.091501619f, 0.104528463f, 0.117537397f,
    0.130526192f, 0.143492622f, 0.156434465f, 0.169349504f, 0.182235525f,
    0.195090322f, 0.207911691f, 0.220697435f, 0.233445364f, 0.246153293f,
    0.258819045f, 0.271440450f, 0.284015345f, 0.296541575f, 0.309016994f,
    0.321439465f, 0.333806859f, 0.346117057f, 0.358367950f, 0.370557438f,
    0.382683432f, 0.394743856f, 0.406736643f, 0.418659738f, 0.430511097f,
    0.442288690f, 0.453990500f, 0.465614520f, 0.477158760f, 0.488621241f,
    0.500000000f, 0.511293086f, 0.522498565f, 0.533614516f, 0.544639035f,
    0.555570233f, 0.566406237f, 0.577145190f, 0.587785252f, 0.598324601f,
    0.608761429f, 0.619093949f, 0.629320391f, 0.639439002f, 0.649448048f,
    0.659345815f, 0.669130606f, 0.678800746f, 0.688354576f, 0.697790460f,
    0.707106781f, 0.716301943f, 0.725374371f, 0.734322509f, 0.743144825f,
    0.751839807f, 0.760405966f, 0.768841832f, 0.777145961f, 0.785316931f,
    0.793353340f, 0.801253813f, 0.809016994f, 0.816641555f, 0.824126189f,
    0.831469612f, 0.838670568f, 0.845727822f, 0.852640164f, 0.859406412f,
    0.866025404f, 0.872496007f, 0.878817113f, 0.884987637f, 0.891006524f,
    0.896872742f, 0.902585284f, 0.908143174f, 0.913545458f, 0.918791210f,
    0.923879533f, 0.928809553f, 0.933580426f, 0.938191336f, 0.942641491f,
    0.946930129f, 0.951056516f, 0.955019944f, 0.958819735f, 0.962455236f,
    0.965925826f, 0.969230910f, 0.972369920f, 0.975342321f, 0.978147601f,
    0.980785280f, 0.983254908f, 0.985556059f, 0.987688341f, 0.989651387f,
    0.991444861f, 0.993068457f, 0.994521895f, 0.995804928f, 0.996917334f,
    0.997858923f, 0.998629535f, 0.999229036f, 0.999657325f, 0.999914328f,
    1.000000000f,
};
static_assert(sizeof quarter_sine / sizeof *quarter_sine == QUARTER + 1);

static float sine(int angle) {
    int step = (angle + TURN) % TURN;
    const bool negative = step >= 2 * QUARTER;
    if (negative) {
        step -= 2 * QUARTER;
    }
    if (step > QUARTER) {
        step = 2 * QUARTER - step;
    }
    return negative ? -quarter_sine[step] : quarter_sine[step];
}

static void advance(game *state, unsigned mask, int ticks) {
    const int speed = 1;
    const int dx = !!(mask & INPUT_RIGHT) - !!(mask & INPUT_LEFT);
    const int dy = !!(mask & INPUT_UP) - !!(mask & INPUT_DOWN);
    state->azimuth = (state->azimuth + dx * speed * ticks + TURN) % TURN;
    state->elevation += dy * speed * ticks;
    if (state->elevation > ELEVATION_LIMIT) {
        state->elevation = ELEVATION_LIMIT;
    } else if (state->elevation < -ELEVATION_LIMIT) {
        state->elevation = -ELEVATION_LIMIT;
    }
}

static void project(game *state, uint32_t width, uint32_t height) {
    const float radius_m = 1.75f;
    const float near_m = 0.1f;
    const float far_m = 10.0f;
    const float depth = far_m / (far_m - near_m);
    const float sy = 1.73205081f; // cot(60 degrees / 2)
    const float sx = sy * (float)height / (float)width;
    const float sa = sine(state->azimuth);
    const float ca = sine(state->azimuth + QUARTER);
    const float se = sine(state->elevation);
    const float ce = sine(state->elevation + QUARTER);

    // Row-major clip transform. The first two rows follow camera right
    // and up. The last gives forward distance w, with z = depth * (w - near).
    float *t = state->transform;
    t[0] = sx * ca;
    t[1] = 0;
    t[2] = -sx * sa;
    t[3] = 0;
    t[4] = -sy * sa * se;
    t[5] = sy * ce;
    t[6] = -sy * ca * se;
    t[7] = 0;
    t[12] = -sa * ce;
    t[13] = -se;
    t[14] = -ca * ce;
    t[15] = radius_m;
    t[8] = depth * t[12];
    t[9] = depth * t[13];
    t[10] = depth * t[14];
    t[11] = depth * (radius_m - near_m);
#ifdef OLIVIA_PBR
    t[16] = -radius_m * t[12];
    t[17] = -radius_m * t[13];
    t[18] = -radius_m * t[14];
    t[19] = 1;
#endif
}

static const float *simulate(void *storage, double elapsed_s, input_sample input,
                             uint32_t width, uint32_t height) {
    game *state = storage;
    if (!width || !height) {
        return state->transform;
    }
    int ticks = (int)engine_steps(&state->fraction, elapsed_s);
    state->pending |= input.pressed;
    if (ticks) {
        if (state->pending & ~input.held) {
            advance(state, input.held | state->pending, 1);
            --ticks;
        }
        state->pending = 0;
        advance(state, input.held, ticks);
    }
    project(state, width, height);
    return state->transform;
}

#ifndef OLIVIA_MODULE
static game state;
#endif

#ifdef OLIVIA_UI
void viewer_angles(const void *storage, int32_t *azimuth, int32_t *elevation) {
#ifndef OLIVIA_MODULE
    storage = &state;
#endif
    const game *camera = storage;
    *azimuth = camera->azimuth * 75;
    *elevation = camera->elevation * 75;
}

void viewer_reset(void *storage) {
#ifndef OLIVIA_MODULE
    storage = &state;
#endif
    game *camera = storage;
    camera->azimuth = camera->elevation = 0;
    camera->pending = 0;
    camera->fraction = 0;
}
#endif

#ifndef OLIVIA_MODULE
const float *olivia_frame(double elapsed_s, input_sample input, uint32_t width, uint32_t height) {
    return simulate(&state, elapsed_s, input, width, height);
}
#else
static void start(void *storage, float x, float y) {
    (void)x;
    (void)y;
    game *state = storage;
    *state = (game){0};
}

const olivia_api *olivia_query(uint32_t abi) {
#ifdef OLIVIA_LIVE_ASSET
    static const olivia_asset_api api = {
        .frame_floats = FRAME_FLOATS,
        .base = {
            .abi = OLIVIA_ASSET_ABI,
#elif defined(OLIVIA_PBR)
    static const olivia_pbr_api api = {
        .surface = &olivia_surface,
        .base = {
            .abi = OLIVIA_PBR_ABI,
#else
    static const olivia_mesh_api api = {
        .mesh = &olivia_geometry,
        .base = {
            .abi = OLIVIA_MESH_ABI,
#endif
            .layout = LAYOUT, .size = sizeof(game), .alignment = _Alignof(game),
            .start = start, .frame = simulate,
        },
    };
    return abi == api.base.abi ? &api.base : NULL;
}
#endif
