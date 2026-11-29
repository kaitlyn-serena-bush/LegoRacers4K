// [library:3d] Still pictures of parts of the screen (the race pickers' preview grid).
//
// The game renders a 3D preview into a screen area once; MiniwinStill_Capture asks for that area
// to be read back when the frame is presented (MiniwinStill_Service, called from each backend's
// Present after the frame-dump hook, while the scene target still holds the frame). The pixels
// become a backend texture the first time the still is drawn, and MiniwinStill_Draw draws it at
// that point of a later frame, in game coordinates (shifted into the widescreen canvas like every
// game draw). Captures and draws happen on the game thread.

#include "renderbackend.h"

#include <SDL3/SDL.h>
#include <map>
#include <miniwin/miniwinapp.h>
#include <vector>

namespace
{

struct Still {
	// Requested area, in canvas coordinates (game x + wide extra).
	float m_x = 0.f;
	float m_y = 0.f;
	float m_w = 0.f;
	float m_h = 0.f;
	bool m_captured = false;
	int m_scaleKey = 0; // the presented frame's size when captured (see ScaleKey)
	int m_width = 0;
	int m_height = 0;
	std::vector<Uint8> m_rgba; // until the texture is made
	Uint32 m_texture = 0;
};

std::map<int, Still> g_stills;
int g_nextId = 1;
bool g_pending = false;

int ScaleKey(MiniwinRenderBackend* p_backend)
{
	return p_backend ? (p_backend->m_vpW << 16) ^ (p_backend->m_vpH << 2) ^ p_backend->m_width : 0;
}

void Draw(MiniwinRenderBackend* p_backend, const MiniwinRasterState& p_state, const D3DTLVERTEX* p_vertices)
{
	static const Uint16 c_indices[6] = {0, 1, 2, 0, 2, 3};
	p_backend->DrawTriangles(p_state, p_vertices, 4, c_indices, 6);
}

void Quad(D3DTLVERTEX* p_out, float p_x0, float p_y0, float p_x1, float p_y1, Uint32 p_color)
{
	float extra = (float) g_miniwinWideExtra;
	const float xs[4] = {p_x0, p_x1, p_x1, p_x0};
	const float ys[4] = {p_y0, p_y0, p_y1, p_y1};
	for (int i = 0; i < 4; i++) {
		D3DTLVERTEX& v = p_out[i];
		v.sx = xs[i] + extra;
		v.sy = ys[i];
		v.sz = 0.f;
		v.rhw = 1.f;
		v.color = p_color;
		v.specular = 0;
		v.tu = 0.f;
		v.tv = 0.f;
	}
}

} // namespace

int MiniwinStill_Capture(float p_x, float p_y, float p_w, float p_h)
{
	if (p_w <= 0.f || p_h <= 0.f) {
		return 0;
	}
	int id = g_nextId++;
	Still& still = g_stills[id];
	still.m_x = p_x + (float) g_miniwinWideExtra;
	still.m_y = p_y;
	still.m_w = p_w;
	still.m_h = p_h;
	g_pending = true;
	return id;
}

bool MiniwinStill_Ready(int p_id)
{
	auto it = g_stills.find(p_id);
	return it != g_stills.end() && it->second.m_captured && it->second.m_scaleKey == ScaleKey(MiniwinBackend_Get());
}

void MiniwinStill_Release(int p_id)
{
	auto it = g_stills.find(p_id);
	if (it == g_stills.end()) {
		return;
	}
	if (it->second.m_texture) {
		if (MiniwinRenderBackend* backend = MiniwinBackend_Get()) {
			backend->DestroyTexture(it->second.m_texture);
		}
	}
	g_stills.erase(it);
}

void MiniwinStill_Draw(int p_id, float p_x0, float p_y0, float p_x1, float p_y1, bool p_mirror)
{
	MiniwinRenderBackend* backend = MiniwinBackend_Get();
	auto it = g_stills.find(p_id);
	if (!backend || it == g_stills.end() || !it->second.m_captured) {
		return;
	}
	Still& still = it->second;
	if (!still.m_texture) {
		still.m_texture = backend->CreateTexture(still.m_width, still.m_height, still.m_rgba.data(), true);
		std::vector<Uint8>().swap(still.m_rgba);
		if (!still.m_texture) {
			return;
		}
	}

	MiniwinRasterState state;
	state.zEnable = false;
	state.zWrite = false;
	state.zFunc = D3DCMP_ALWAYS;
	state.alphaBlend = false;
	state.textured = true;
	state.textureId = still.m_texture;
	state.textureLinear = true;
	state.textureWrap = false;
	state.colorOp = MiniwinTextureOp::Texture;
	state.alphaOp = MiniwinTextureOp::Texture;

	D3DTLVERTEX vertices[4];
	Quad(vertices, p_x0, p_y0, p_x1, p_y1, 0xffffffff);
	const float u0 = p_mirror ? 1.f : 0.f;
	const float u1 = p_mirror ? 0.f : 1.f;
	vertices[0].tu = u0;
	vertices[1].tu = u1;
	vertices[2].tu = u1;
	vertices[3].tu = u0;
	vertices[2].tv = 1.f;
	vertices[3].tv = 1.f;
	Draw(backend, state, vertices);
}

void MiniwinStill_Fill(float p_x0, float p_y0, float p_x1, float p_y1, unsigned int p_argb)
{
	MiniwinRenderBackend* backend = MiniwinBackend_Get();
	if (!backend || p_x1 <= p_x0 || p_y1 <= p_y0) {
		return;
	}
	MiniwinRasterState state;
	state.zEnable = false;
	state.zWrite = false;
	state.zFunc = D3DCMP_ALWAYS;
	state.alphaBlend = (p_argb >> 24) != 0xff;
	state.textured = false;
	state.colorOp = MiniwinTextureOp::Diffuse;
	state.alphaOp = MiniwinTextureOp::Diffuse;
	D3DTLVERTEX vertices[4];
	Quad(vertices, p_x0, p_y0, p_x1, p_y1, p_argb);
	Draw(backend, state, vertices);
}

// Reads the frame back once for every capture asked for during it.
void MiniwinStill_Service(MiniwinRenderBackend* p_backend)
{
	if (!g_pending || !p_backend) {
		return;
	}
	g_pending = false;
	SDL_Surface* shot = p_backend->ReadBackbuffer();
	if (!shot) {
		return;
	}
	const float scaleX = (float) shot->w / (float) p_backend->m_width;
	const float scaleY = (float) shot->h / (float) p_backend->m_height;
	const int key = ScaleKey(p_backend);
	for (auto& entry : g_stills) {
		Still& still = entry.second;
		if (still.m_captured) {
			continue;
		}
		int x0 = SDL_clamp((int) SDL_lroundf(still.m_x * scaleX), 0, shot->w);
		int y0 = SDL_clamp((int) SDL_lroundf(still.m_y * scaleY), 0, shot->h);
		int x1 = SDL_clamp((int) SDL_lroundf((still.m_x + still.m_w) * scaleX), 0, shot->w);
		int y1 = SDL_clamp((int) SDL_lroundf((still.m_y + still.m_h) * scaleY), 0, shot->h);
		still.m_captured = true;
		still.m_scaleKey = key;
		still.m_width = SDL_max(1, x1 - x0);
		still.m_height = SDL_max(1, y1 - y0);
		still.m_rgba.assign((size_t) still.m_width * still.m_height * 4, 0);
		if (x1 > x0 && y1 > y0) {
			for (int y = 0; y < still.m_height; y++) {
				const Uint8* src = (const Uint8*) shot->pixels + (size_t) (y0 + y) * shot->pitch + (size_t) x0 * 4;
				Uint8* dst = still.m_rgba.data() + (size_t) y * still.m_width * 4;
				SDL_memcpy(dst, src, (size_t) still.m_width * 4);
				for (int x = 0; x < still.m_width; x++) {
					dst[x * 4 + 3] = 0xff;
				}
			}
		}
	}
	SDL_DestroySurface(shot);
}
