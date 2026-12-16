#include "curvature.h"
#include "video_effects.h"

#define GRID 24
#define SIDE (GRID + 1)

static SDL_Vertex vertices[SIDE * SIDE];
static int indices[GRID * GRID * 6];
static SDL_Rect previous;
static int previous_curve = -1;

static void build_mesh(const SDL_Rect *r, int curve)
{
    float strength = curve * 0.0015f;

    for (int y = 0; y <= GRID; y++)
    {
        for (int x = 0; x <= GRID; x++)
        {
            float u = (float)x / GRID;
            float v = (float)y / GRID;
            float nx = u * 2.0f - 1.0f;
            float ny = v * 2.0f - 1.0f;
            SDL_Vertex *p = &vertices[y * SIDE + x];
            float px = nx * (1.0f - strength * ny * ny);
            float py = ny * (1.0f - strength * nx * nx);

            p->position.x = r->x + (px + 1.0f) * r->w / 2;
            p->position.y = r->y + (py + 1.0f) * r->h / 2;
            p->tex_coord = (SDL_FPoint){u, v};
            p->color = (SDL_Color){255, 255, 255, 255};
        }
    }

    int n = 0;
    for (int y = 0; y < GRID; y++)
        for (int x = 0; x < GRID; x++)
        {
            int a = y * SIDE + x;
            indices[n++] = a;
            indices[n++] = a + 1;
            indices[n++] = a + SIDE;
            indices[n++] = a + 1;
            indices[n++] = a + SIDE + 1;
            indices[n++] = a + SIDE;
        }

    previous = *r;
    previous_curve = curve;
}

int wiiu_curvature_draw(SDL_Renderer *renderer,
    SDL_Texture *texture, const SDL_Rect *destination)
{
    int curve = video_effects.curvature;
    if (!curve)
        return SDL_RenderCopy(renderer, texture, NULL, destination);

    if (curve != previous_curve ||
        !SDL_RectEquals(&previous, destination))
        build_mesh(destination, curve);

    return SDL_RenderGeometry(renderer, texture,
        vertices, SIDE * SIDE, indices, GRID * GRID * 6);
}
