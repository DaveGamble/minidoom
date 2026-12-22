// The tables of line types, things and animated textures are based on The Unofficial Doom Specs v1.666 (1994) by Matt Fell. (UDS in the comments below)
#include "ViewRenderer.hpp"
#include <cassert>
#include <algorithm>
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define _USE_MATH_DEFINES
#include <math.h>
#ifdef WIN32
#define strncasecmp(a,b,c) _strnicmp(a,b,c)
#else
#include <strings.h>
#endif

const float light_depth = 0.025, sector_light_scale = -0.125, light_offset = 15;
const float player_height = 56;

// What each line type does. See lineinfo.inc.
enum { mDoor, rDoor, Ceil, Crush, Lift, Floor, Stair, MvFlr, Light, Exit, Telpt, Spec };	// Class. Up to Crush they move the ceiling, then up to MvFlr the floor.
enum { quiet, silent, door, blaze, lift, mover, crush, clunk, tport };	// Sound.
enum { still = 0, slow = 1, med = 2, fast = 4, turbo = 8 };	// Speed, in units per tic. (35 a second)
enum { same, TX, TXP, NXP };	// Change of floor texture and sector type.
enum { Here, OwnF, LIF, LEF, HEF, nhEF, LIC, LEC, HEC,	// Destination: Lowest/Highest/next-higher, Including/Excluding itself, Floor/Ceiling...
	SLT, Donut, Steps, Stop, Next, Secret, Tport, Value, LE, HE, Blink, Scroll };	// ...and the ones we don't do yet. SLT is up by the height of the smallest lower texture.
enum { BlueKey = 1, RedKey = 2, YellowKey = 4, Crushes = 8, FastHurt = 16, SlowHurt = 32, Repeats = 64, MonstersOnly = 128 };	// Flags.
struct LineInfo { int type, cls; const char *act; int sound, speed, rest, change, dest, offset, flags; };
static const LineInfo lineinfos[] = {
#include "lineinfo.inc"
};
static const LineInfo *getLineInfo(int type) { for (const LineInfo &i : lineinfos) if (i.type == type) return &i; return nullptr; }

ViewRenderer::ViewRenderer(int renderXSize, int renderYSize, const char *wadname, const char *mapName)
: renderWidth(renderXSize)
, invRenderWidth(1.f / renderXSize)
, renderHeight(renderYSize)
, invRenderHeight(1.f / renderYSize)
, halfRenderWidth(renderXSize / 2)
, halfRenderHeight(renderYSize / 2)
, distancePlayerToScreen(halfRenderWidth)	// 90 here is FOV
, ceilingClipHeight(renderWidth)
, floorClipHeight(renderWidth)
, renderLaters(renderWidth)
, renderMarks(renderWidth)
, screenBuffer(new uint8_t[renderXSize * renderYSize])
, rowlen(renderXSize)
, wad(wadname)
, didload(false)
{
	if (!wad.didLoad()) return;
	std::vector<uint8_t> ll = wad.getLumpNamed("COLORMAP");
	for (int i = 0; i < 34; i++) memcpy(lights[i], ll.data() + 256 * i, 256);
	std::vector<uint8_t> pp = wad.getLumpNamed("PLAYPAL");
	for (int i = 0; i < 256; i++) pal[i] = (pp[i * 3 + 0] << 24) | (pp[i * 3 + 1] << 16) | (pp[i * 3 + 2] << 8) | 255;
	weapon = wad.getPatch("PISGA0");
	didload = loadMap(mapName);
}

bool ViewRenderer::loadMap(const char *mapName)
{
	int li = wad.findLumpByName(mapName);
	if (li == -1) return false;	// No such map, so stay on this one.
	map = mapName;
	things.clear(); sectors.clear(); sidedefs.clear(); linedefs.clear(); segs.clear(); subsectors.clear(); nodes.clear();

	std::vector<uint8_t> data; const uint8_t *ptr; size_t size;
	auto seek = [&](const char *name) { data = wad.getLumpNamed(name, li); ptr = data.data(); size = data.size(); return ptr; };
	
	std::vector<Vertex> vertices;
	if (seek("VERTEXES")) for (int i = 0; i < size; i += sizeof(Vertex)) vertices.push_back(*(Vertex*)(ptr + i));

	std::vector<const Texture *> skyt = wad.getTexture("SKY1");
	const Texture *skytex = skyt.size() ? skyt[0] : nullptr;

	struct WADSector { int16_t fh, ch; char floorTexture[8], ceilingTexture[8]; uint16_t lightlevel, type, tag; };
	if (seek("SECTORS")) for (int i = 0; i < size; i += sizeof(WADSector))
	{
		WADSector *ws = (WADSector*)(ptr + i);
		const Texture * sky = (!strncasecmp(ws->ceilingTexture, "F_SKY", 5)) ? skytex : nullptr;
		sectors.push_back({ws->fh, ws->ch, wad.getFlat(ws->floorTexture), wad.getFlat(ws->ceilingTexture), ws->lightlevel, ws->lightlevel, ws->lightlevel, ws->type, ws->tag, sky});
	}

	struct WADSidedef { int16_t dx, dy; char upperTexture[8], lowerTexture[8], middleTexture[8]; uint16_t sector; };
	if (seek("SIDEDEFS")) for (int i = 0; i < size; i += sizeof(WADSidedef))
	{
		WADSidedef *ws = (WADSidedef*)(ptr + i);
		sidedefs.push_back({ws->dx, ws->dy, wad.getTexture(ws->upperTexture), wad.getTexture(ws->middleTexture), wad.getTexture(ws->lowerTexture), sectors.data() + ws->sector});
	}

	struct WADLinedef { uint16_t start, end, flags, type, sectorTag, rSidedef, lSidedef; }; // Sidedef 0xFFFF means there is no sidedef
	if (seek("LINEDEFS")) for (int i = 0; i < size; i += sizeof(WADLinedef))
	{
		WADLinedef *wl = (WADLinedef*)(ptr + i);
		linedefs.push_back({vertices[wl->start], vertices[wl->end], wl->flags, wl->type, wl->sectorTag, {},
			(wl->rSidedef == 0xFFFF) ? nullptr : sidedefs.data() + wl->rSidedef, (wl->lSidedef == 0xFFFF) ? nullptr : sidedefs.data() + wl->lSidedef
		});
	}

	struct WADSeg { uint16_t start, end, slopeAngle, linedef, dir, offset; }; // Direction: 0 same as linedef, 1 opposite of linedef Offset: distance along linedef to start of seg
	if (seek("SEGS")) for (int i = 0; i < size; i += sizeof(WADSeg))
	{
		WADSeg *ws = (WADSeg*)(ptr + i);
		Linedef *pLinedef = &linedefs[ws->linedef];
		Sidedef *pRightSidedef = ws->dir ? pLinedef->lSidedef : pLinedef->rSidedef;
		Sidedef *pLeftSidedef = ws->dir ? pLinedef->rSidedef : pLinedef->lSidedef;
		segs.push_back({vertices[ws->start], vertices[ws->end], (float)(ws->slopeAngle * M_PI * 2 / 65536.f), pLinedef, pRightSidedef, ws->dir, (float)ws->offset,
			sqrtf((vertices[ws->start].x - vertices[ws->end].x) * (vertices[ws->start].x - vertices[ws->end].x) + (vertices[ws->start].y - vertices[ws->end].y) * (vertices[ws->start].y - vertices[ws->end].y)),
			(pRightSidedef) ? pRightSidedef->sector : nullptr, (pLeftSidedef) ? pLeftSidedef->sector : nullptr});
	}
	struct WADThing { int16_t x, y; uint16_t angle, type, flags; };
	if (seek("THINGS")) for (int i = 0; i < size; i += sizeof(WADThing)) {WADThing *wt = (WADThing*)(ptr + i); things.push_back({wt->x, wt->y, wt->angle, wt->type, wt->flags});}
	if (seek("NODES")) for (int i = 0; i < size; i += sizeof(Node)) nodes.push_back(*(Node*)(ptr + i));
	if (seek("SSECTORS")) for (int i = 0; i < size; i += sizeof(Subsector)) subsectors.push_back(*(Subsector*)(ptr + i));
	
	auto addLinedef = [](Linedef &l, Sidedef *s) { if (s && s->sector) s->sector->linedefs.push_back(&l); };
	for (int i = 0; i < linedefs.size(); i++) { addLinedef(linedefs[i], linedefs[i].rSidedef); addLinedef(linedefs[i], linedefs[i].lSidedef); }
	for (Linedef &l : linedefs)
	{
		const LineInfo *info = getLineInfo(l.type);
		if (info && info->cls == mDoor) { if (l.lSidedef) l.targets.push_back(l.lSidedef->sector); }	// Doors you open by hand: the target is just the sector behind the line.
		else if (l.type && l.tag) for (Sector &s : sectors) if (s.tag == l.tag) l.targets.push_back(&s);
	}
	for (Sector &s : sectors)
	{
		if (!s.type) continue;	// Skip these.
		uint16_t minlight = s.lightlevel;
		for (Linedef *l : s.linedefs)
		{
			if (l->lSidedef && l->lSidedef->sector && l->lSidedef->sector != &s) minlight = std::min(minlight, l->lSidedef->sector->lightlevel);
			if (l->rSidedef && l->rSidedef->sector && l->rSidedef->sector != &s) minlight = std::min(minlight, l->rSidedef->sector->lightlevel);
		}
		s.minlightlevel = (minlight == s.lightlevel) ? 0 : minlight;
	}
	struct thinginfo { int id; char name[5], anim[7]; int flags; };
	static std::vector<thinginfo> thinginfos = {	// UDS 1.666 list of things.
#include "thinginfo.inc"
	};
	
	things.erase(std::remove_if(things.begin(), things.end(), [] (const Thing& t) { return !(t.flags & 2); }), things.end());
	things.erase(std::remove_if(things.begin(), things.end(), [] (const Thing& t) { return (t.flags & 16); }), things.end());

	for (Thing& t : things)
	{
		if (t.type == 11 || (t.type >= 1 && t.type <=4)) continue;// Player start positions.
		std::vector<thinginfo>::iterator info = std::lower_bound(thinginfos.begin(), thinginfos.end(), t.type, [] (const thinginfo &a, const int &b) { return a.id < b; });
		
		if (info == thinginfos.end() || info->id != t.type) {printf("Unknown thing, id %d\n", t.type); continue;}
		const char *basename = info->name;
		t.attr = info->flags;
		
		for (const char *anim = info->anim; *anim && *anim != ' '; anim++)
		{
			if (*anim == '+')
			{
				std::vector<const char*> all = wad.getPatchesStartingWith(basename);
				for (const char *s : all) t.imgs.push_back(wad.getPatch(s));
			}
			else
			{
				char buffer[9]; memset(buffer, 0, 9);
				snprintf(buffer, 9, "%s%c0", basename, toupper(*anim));
				t.imgs.push_back(wad.getPatch(buffer));
			}
		}
		sectorAt({(float)t.x, (float)t.y})->things.push_back(&t);
	}
	
	const Thing* t = getThing(1);
	if (t)
	{
		view.x = t->x;
		view.y = t->y;
		view.angle = t->angle * M_PI / 180;
		view.cosa = cos(view.angle);
		view.sina = sin(view.angle);
	}
	view.z = 41;
	view.pitch = 0;
	return true;
}

ViewRenderer::~ViewRenderer() {delete[] screenBuffer;}

void ViewRenderer::findLinesInBox(int n, float x1, float y1, float x2, float y2, std::vector<const Linedef*>& out) const
{
	if (!(n & kSubsectorIdentifier))	// Traverse BSP to find subsectors
	{
		int sides = 0;
		for (int i = 0; i < 4; i++) sides += isPointOnLeftSide({(i & 1) ? x2 : x1, (i & 2) ? y2 : y1}, n);
		if (sides != 0) findLinesInBox(nodes[n].lChild, x1, y1, x2, y2, out);
		if (sides != 4) findLinesInBox(nodes[n].rChild, x1, y1, x2, y2, out);
		return;
	}

	const Subsector &sub = subsectors[n & ~kSubsectorIdentifier];
	for (int i = 0; i < sub.numSegs; i++)
	{
		const Linedef *l = segs[sub.firstSeg + i].linedef;
		bool alreadyfound = false; for (int j = 0; !alreadyfound && j < out.size() ; j++) if (out[j] == l) alreadyfound = true;
		if (alreadyfound) continue;
		if ((l->start.x < x1 && l->end.x < x1) || (l->start.x > x2 && l->end.x > x2)) continue;	// skip out of range.
		if ((l->start.y < y1 && l->end.y < y1) || (l->start.y > y2 && l->end.y > y2)) continue;
		out.push_back(l);
	}
}

void ViewRenderer::moveBy(float fwd, float side)
{
	constexpr float radius = 16, skin = 1.f / 32, maxStepUp = 24, maxMove = 4;
	const float dx = fwd * view.cosa + side * view.sina, dy = fwd * view.sina - side * view.cosa;
	const float len = fabs(fwd) + fabs(side), reach = len + radius * 2;
	if (len == 0) return;

	std::vector<const Linedef *> nearby, triggers;
	findLinesInBox((int)nodes.size() - 1, view.x - reach, view.y - reach, view.x + reach, view.y + reach, nearby);
	
	const int steps = ceilf(len / maxMove);
	for (int s = 0; s < steps; s++)
	{
		const float floorHere = sectorAt(view)->floorHeight;
		float x = view.x + dx / steps, y = view.y + dy / steps;
		for (int tries = 0; tries < 8; tries++)
		{
			float worst = 0, outx = 0, outy = 0, outSq = 0;
			for (const Linedef *l : nearby)
			{
				const float lx = l->end.x - l->start.x, ly = l->end.y - l->start.y, lenSq = lx * lx + ly * ly;
				const float vx = view.x - l->start.x, vy = view.y - l->start.y, px = x - l->start.x, py = y - l->start.y;
				const bool right = vx * ly >= vy * lx;

				// a and b: vectors to v and p from the nearest point on the line to each. (0 = start, 1 = end)
				const float vt = clamp((vx * lx + vy * ly) / lenSq, 0.f, 1.f), along = (px * lx + py * ly) / lenSq, pt = clamp(along, 0.f, 1.f);
				const float ax = vx - vt * lx, ay = vy - vt * ly, bx = px - pt * lx, by = py - pt * ly;
				const bool through = along == pt && (px * ly >= py * lx) != right;
				const float bSq = (bx * bx + by * by) * (through ? -1 : 1);	// -ve: gone through it.
				const float allowedSq = std::min(radius * radius, ax * ax + ay * ay);	// Never get closer than radius, or than we already were.
				if (allowedSq - bSq <= worst) continue;	// Not in the way, or we've seen worse.

				if (l->lSidedef && l->rSidedef && !(l->flags & 1))	// Can we ignore this because it's effectively a step?
				{
					const Sector *here = (right ? l->rSidedef : l->lSidedef)->sector, *there = (right ? l->lSidedef : l->rSidedef)->sector;
					const float floor = std::max(floorHere, (float)here->floorHeight), ceiling = std::min(here->ceilingHeight, there->ceilingHeight);
					if (there->floorHeight - floor <= maxStepUp && ceiling - std::max(floor, (float)there->floorHeight) >= player_height) continue;	// Can step over this one, and fit under it.
				}

				worst = allowedSq - bSq; outx = bx; outy = by; outSq = bSq;
			}
			if (worst == 0)	// Fits! If we never get here, it's too tight, so stay put.
			{
				const float mx = x - view.x, my = y - view.y;	// The move we actually made.
				for (const Linedef *l : nearby)
				{
					if (!l->type) continue;
					const float lx = l->end.x - l->start.x, ly = l->end.y - l->start.y;
					const float vx = view.x - l->start.x, vy = view.y - l->start.y, px = x - l->start.x, py = y - l->start.y;
					const bool changedSides = (vx * ly >= vy * lx) != (px * ly >= py * lx);	// v and p are on different sides of the line...
					const bool betweenEnds = (vx * my >= vy * mx) != ((vx - lx) * my >= (vy - ly) * mx);	// ...and its ends are on different sides of the move.
					if (changedSides && betweenEnds) triggers.push_back(l);
				}
				view.x = x; view.y = y;
				break;
			}
			if (outSq == 0) break;	// Dead on the line, so there's no way out to follow. Stay put.
			const float push = (outSq < 0 ? -1 : 1) * (sqrtf(worst + outSq) + skin) / sqrtf(fabsf(outSq)) - 1;	// Stretch b until it's long enough. -ve flips it to the other side.
			x += outx * push;
			y += outy * push;
		}
	}

	// Process triggers!
	for (const Linedef *l : triggers) trigger(l, false);
}

void ViewRenderer::rotateBy(float dt)
{
	view.angle += dt;
	view.angle -= M_PI * 2 * floorf(0.5 * view.angle * M_1_PI);
	view.cosa = cos(view.angle);
	view.sina = sin(view.angle);
}

void ViewRenderer::updatePitch(float dp) { view.pitch = clamp(view.pitch - dp, -1.f, 1.f); }

void ViewRenderer::use()
{
	const float reach = 64, mx = view.cosa * reach, my = view.sina * reach;	// An arm's length in front of us.
	std::vector<const Linedef *> nearby;
	findLinesInBox((int)nodes.size() - 1, std::min(view.x, view.x + mx), std::min(view.y, view.y + my), std::max(view.x, view.x + mx), std::max(view.y, view.y + my), nearby);

	const Linedef *nearest = nullptr;
	float nearestT = 1;
	bool nearestRight = false;
	for (const Linedef *l : nearby)
	{
		const float lx = l->end.x - l->start.x, ly = l->end.y - l->start.y, vx = view.x - l->start.x, vy = view.y - l->start.y;
		const float from = vx * ly - vy * lx, to = from + mx * ly - my * lx;	// Which side is each end of our reach on?
		if ((from >= 0) == (to >= 0) || (vx * my >= vy * mx) == ((vx - lx) * my >= (vy - ly) * mx)) continue;	// Doesn't touch the line.
		if (!l->type && l->lSidedef && l->rSidedef)	// Can we reach through it?
		{
			const Sector *a = l->lSidedef->sector, *b = l->rSidedef->sector;
			if (std::min(a->ceilingHeight, b->ceilingHeight) > std::max(a->floorHeight, b->floorHeight)) continue;
		}
		const float t = from / (from - to);	// How far along our reach.
		if (t < nearestT) { nearestT = t; nearest = l; nearestRight = from >= 0; }
	}
	if (nearest && nearestRight) trigger(nearest, true);	// Only works from the front.
}

void ViewRenderer::trigger(const Linedef *l, bool used)
{
	const LineInfo *info = getLineInfo(l->type);
	if (!info || !strchr(info->act, used ? 'S' : 'W')) return;	// Walked over a switch, or poked at a walkover.
	if (info->cls == Exit) { exitMap(info->dest == Secret); return; }
	if (info->dest > Steps || info->dest == SLT || (info->dest != Steps && info->flags & (Crushes | Repeats))) return;	// Not one we do yet.
	const bool ceiling = info->cls <= Crush;
	const float speed = info->speed * 35 / 60.f;	// Original speeds, at 60fps.

	bool started = false;
	for (Sector *s : l->targets)
	{
		Motion &m = ceiling ? s->ceiling : s->floor;
		if (m.speed)	// Already on the move, so leave it be...
		{
			if (info->cls != mDoor || info->rest < 0) continue;
			if (m.to != m.back) { m.to = m.back; continue; }	// ...unless it's a door you open by hand. Those change their mind: shut it, or if it was already shutting, carry on and open it.
		}

		if (info->dest == Steps)	// Each step is a bit higher than the last. The next one is across the first line that faces out of this one onto the same floor texture.
		{
			int height = s->floorHeight;
			for (Sector *step = s, *next; step; step = next)
			{
				height += info->offset;
				step->floor = {height, height, 0, info->offset == 8 ? speed / 4 : speed};
				next = nullptr;
				for (const Linedef *edge : step->linedefs)
				{
					if (!edge->lSidedef || edge->rSidedef->sector != step) continue;
					Sector *other = edge->lSidedef->sector;
					if (other->floortexture == s->floortexture && !other->floor.speed) { next = other; break; }	// If it's moving it's already a step.
				}
			}
			started = true;
			continue;
		}

		if (info->dest == Donut)	// s is the hole. The ring around it rises to meet whatever's outside, and the hole sinks to match.
		{
			auto across = [](const Linedef *edge, const Sector *from) { return !edge->lSidedef ? nullptr : edge->lSidedef->sector == from ? edge->rSidedef->sector : edge->lSidedef->sector; };
			Sector *ring = across(s->linedefs[0], s), *outside = nullptr;
			if (!ring || ring->floor.speed) continue;
			for (const Linedef *edge : ring->linedefs) if ((outside = across(edge, ring)) && outside != s && outside != ring) break; else outside = nullptr;
			if (!outside) continue;
			s->floor = {outside->floorHeight, outside->floorHeight, 0, speed / 2};
			ring->floor = {outside->floorHeight, outside->floorHeight, 0, speed / 2, 0, outside};
			started = true;
			continue;
		}

		int go[9]; const int here = ceiling ? s->ceilingHeight : s->floorHeight;	// All the places it might go.
		go[Here] = here;
		go[OwnF] = go[LIF] = s->floorHeight;
		go[LIC] = s->ceilingHeight;
		go[LEF] = go[nhEF] = go[LEC] = INT16_MAX;
		go[HEF] = go[HEC] = -500;
		for (const Linedef *edge : s->linedefs) for (const Sidedef *side : {edge->lSidedef, edge->rSidedef})
		{
			if (!side || side->sector == s) continue;
			const int f = side->sector->floorHeight, c = side->sector->ceilingHeight;
			go[LIF] = std::min(go[LIF], f);
			go[LEF] = std::min(go[LEF], f);
			go[HEF] = std::max(go[HEF], f);
			if (f > s->floorHeight) go[nhEF] = std::min(go[nhEF], f);
			go[LIC] = std::min(go[LIC], c);
			go[LEC] = std::min(go[LEC], c);
			go[HEC] = std::max(go[HEC], c);
		}
		if (go[info->dest] == INT16_MAX || go[info->dest] == -500) continue;	// Nowhere to go.

		const int to = go[info->dest] + info->offset;
		const int back = info->rest < 0 ? to : !ceiling ? here : info->dest == OwnF ? go[LEC] - 4 : s->floorHeight;	// Lifts go back where they were. Doors do the opposite of what they just did.
		m = {to, back, info->rest * 60, speed};
		started = true;
	}
	if (started && strchr(info->act, '1')) linedefs[l - linedefs.data()].type = 0;	// That's its one go used up.
}

// Only makes a note of where to go. render does the loading, because whoever called us is still using this map.
void ViewRenderer::exitMap(bool secret)
{
	char name[9];
	if (map[0] == 'E')	// ExMy. The secret level is always M9, and comes back to the map after the one you left.
	{
		static const int secretExit[] = {3, 5, 6, 2};	// Which map has the secret exit, for each episode.
		const int e = map[1] - '0', m = map[3] - '0';
		if (m == 8 && !secret) snprintf(name, 9, "E%dM1", e + 1);	// On to the next episode.
		else snprintf(name, 9, "E%dM%d", e, secret ? 9 : (m == 9) ? secretExit[e - 1] + 1 : m + 1);
	}
	else	// MAPxx. 15 has the exit to 31, 31 has the exit to 32, and both come back to 16.
	{
		const int m = atoi(map.c_str() + 3);
		snprintf(name, 9, "MAP%02d", secret ? ((m == 31) ? 32 : 31) : (m >= 31) ? 16 : m + 1);
	}
	nextMap = name;
}

void ViewRenderer::render(uint8_t *pScreenBuffer, int iBufferPitch)
{
	if (nextMap.size()) { loadMap(nextMap.c_str()); nextMap.clear(); }

	frame++;
	auto move = [](Sector &s, int16_t &height, Motion &m) {
		if (!m.speed) return;
		if (height != m.to)
		{
			m.fraction += m.speed;
			const int units = m.fraction;	// Heights are whole numbers, so save up until there's a whole one to move.
			m.fraction -= units;
			height = (height < m.to) ? std::min(height + units, m.to) : std::max(height - units, m.to);
		}
		else if (m.to == m.back)	// Arrived for good.
		{
			m.speed = 0;
			if (m.becomes) { s.floortexture = m.becomes->floortexture; s.type = m.becomes->type; }
		}
		else if (m.wait) m.wait--;
		else m.to = m.back;	// Head home.
	};
	for (Sector &s : sectors)
	{
		move(s, s.floorHeight, s.floor);
		const bool onHead = s.ceiling.to < s.ceilingHeight && s.ceilingHeight - ceilf(s.ceiling.speed) < s.floorHeight + player_height && sectorAt(view) == &s;
		if (!onHead) move(s, s.ceilingHeight, s.ceiling);	// Don't shut the door on the player.

		if (s.type == 2 || s.type == 4 || s.type == 12) s.lightlevel = ((frame % 60) < 30) ? s.maxlightlevel : s.minlightlevel;
		if (s.type == 3 || s.type == 13) s.lightlevel = ((frame % 120) < 60) ? s.maxlightlevel : s.minlightlevel;
		if (s.type == 1) s.lightlevel = (rand() & 1) ? s.maxlightlevel : s.minlightlevel;

		s.thingsThisFrame = false;
	}
	updatePlayerSubSectorHeight();
	texframe = frame / 20;
	solidWallRanges.clear();
	solidWallRanges.push_back({INT_MIN, -1});
	solidWallRanges.push_back({renderWidth, INT_MAX});
	std::fill(ceilingClipHeight.begin(), ceilingClipHeight.end(), 0);
	std::fill(floorClipHeight.begin(), floorClipHeight.end(), renderHeight);

	renderBSPNodes((int)nodes.size() - 1);
	
	for (int x = 0; x < renderWidth; x++)
	{
		if (!renderLaters[x].size())  {renderMarks[x].clear(); continue;}
		std::sort(renderMarks[x].begin(), renderMarks[x].end(), [] (const renderMark &a, const renderMark &b) {return a.z < b.z; });
		std::sort(renderLaters[x].begin(), renderLaters[x].end(), [] (const renderLater &a, const renderLater &b) {return a.z < b.z; });
		for (int i = (int)renderLaters[x].size() - 1; i >= 0; i--)
		{
			renderLater& r = renderLaters[x][i];
			int from = std::max(0, r.from), to = std::min(r.to, renderHeight);
			for (int c = 0; to > from && c < renderMarks[x].size() && renderMarks[x][c].z < r.z; c++)
			{
				const renderMark &m = renderMarks[x][c];
				if (m.to <= from || m.from > to) continue;
				if (m.from <= from) from = std::max(from, m.to); else to = std::min(to, m.from);
			}
			float v = r.v + (from - r.from) * r.dv;
			for (int y = from; y < to; y++, v += r.dv)
			{
				uint16_t p = r.patch->pixel(r.column, v);
				if (p != 256) screenBuffer[rowlen * y + x] = r.light[p];
			}
		}
		renderLaters[x].clear();
		renderMarks[x].clear();
	}
	
//	weapon->render(screenBuffer, rowlen, -weapon->xoffset * 3, -weapon->yoffset * 3, lights[0], 3);

	const uint8_t *from = screenBuffer;
	for (int y = 0; y < renderHeight; y++)
	{
		uint32_t *to = (uint32_t*)(pScreenBuffer + iBufferPitch * y);
		for (int x = 0; x < renderWidth; x++) *to++ = pal[*from++];
	}
}

void ViewRenderer::addThing(const Thing &thing, const Seg &seg)
{
	const Patch *patch = thing.imgs[texframe % thing.imgs.size()];
	if (!patch) return;
	const float toV1x = thing.x - view.x, toV1y = thing.y - view.y; // Vectors from origin to segment ends.
	const float ca = view.cosa, sa = view.sina, tz = toV1x * ca + toV1y * sa, tx = toV1x * sa - toV1y * ca; // Rotate vectors to be in front of us.

	if (tz <= 0) return;

	int light = clamp(light_offset + seg.rSector->lightlevel * sector_light_scale + tz * light_depth, 0.f, 31.f);

	const float horizon = halfRenderHeight + view.pitch * halfRenderHeight, height = patch->height, scaling = distancePlayerToScreen / tz;

	const float top = (thing.attr & thing_hangs) ? seg.rSector->ceilingHeight + height - patch->yoffset : seg.rSector->floorHeight + patch->yoffset;
	float y1 = horizon + scaling * (view.z - top), y2 = horizon + scaling * (view.z - top + height);
	float dv = tz * invRenderWidth * 2;

	const float xc = distancePlayerToScreen + tx * scaling, scale = patch->width * scaling, xoff = (patch->width - patch->xoffset) * scaling;
	int x1 = std::max(xc - xoff, 0.f), x2 = std::min(xc + scale - xoff, (float)renderWidth);
	float u = dv * (x1 - xc + xoff);

	if (x2 < 0 || x1 >= renderWidth) return;

	for ( ; x1 < x2; x1++, u += dv)
		if (u >= 0 && u < patch->width && y2 > y1)
			renderLaters[x1].push_back({patch, (int)u, (int)y1, (int)y2, 0, dv, tz, lights[light]});
}

void ViewRenderer::addWallInFOV(const Seg &seg)
{
	if (seg.rSector && !seg.rSector->thingsThisFrame)
	{
		(const_cast<Seg&>(seg)).rSector->thingsThisFrame = true;	// Mark it done.
		
		for (int i = 0; i < seg.rSector->things.size(); i++) addThing(*seg.rSector->things[i], seg);
	}
	
	const float toV1x = seg.start.x - view.x, toV1y = seg.start.y - view.y, toV2x = seg.end.x - view.x, toV2y = seg.end.y - view.y; // Vectors from origin to segment ends.
	if (toV1x * toV2y >= toV1y * toV2x) return; // If sin(angle) between the two (computed as dot product of V1 and normal to V2) is +ve, wall is out of view. (It's behind us)

	const float ca = view.cosa, sa = view.sina;
	const float tov1z = toV1x * ca + toV1y * sa, tov2z = toV2x * ca + toV2y * sa;
	const float tov1x = toV1x * sa - toV1y * ca, tov2x = toV2x * sa - toV2y * ca;	// Rotate vectors to be in front of us.
	// z = how far in front of us it is. -ve values are behind. +ve values are in front.
	// x = position left to right. left = -1, right = 1.

	if (tov1z < tov1x && tov2z < -tov2x) return;	// V1 is right of FOV and V2 is left of FOV
	if (tov1z < -tov1x && tov2z < -tov2x) return;	// Both points are to the left.
	if (tov1z < tov1x && tov1z > -tov1x) return;	// V1 is within 45 degrees of the X axis (it's on your right hand side, out of the FOV). Both points are to the right.

	const int x1 = (tov1z < -tov1x) ? 0 : distancePlayerToScreen + round(tov1x * halfRenderWidth / tov1z);
	const int x2 = (tov2z < tov2x) ? renderWidth : distancePlayerToScreen + round(tov2x * halfRenderWidth / tov2z);

	if (x1 == x2) return; // Skip same pixel wall
	bool solid =  (!seg.lSector || seg.lSector->ceilingHeight <= seg.rSector->floorHeight || seg.lSector->floorHeight >= seg.rSector->ceilingHeight); // Handle walls and closed door

	if (!solid && (seg.lSector->sky && seg.lSector->sky == seg.rSector->sky) && !seg.sidedef->middletexture.size()
		&& seg.rSector->floorHeight == seg.lSector->floorHeight
		&& seg.lSector->floortexture == seg.rSector->floortexture && seg.lSector->lightlevel == seg.rSector->lightlevel) return;
	
	if (solid && solidWallRanges.size() < 2) return;

	std::list<SolidSegmentRange>::iterator f = solidWallRanges.begin(); while (x1 - 1 > f->end) ++f;

	if (x1 < f->start)
	{
		if (x2 < f->start - 1)
		{
			storeWallRange(seg, x1, x2, tov1x, tov2x, tov1z, tov2z); //All of the wall is visible, so insert it
			if (solid) solidWallRanges.insert(f, {x1, x2});
			return;
		}
		storeWallRange(seg, x1, f->start - 1, tov1x, tov2x, tov1z, tov2z); // The end is already included, just update start
		if (solid) f->start = x1;
	}
	
	if (x2 <= f->end) return; // This part is already occupied
	std::list<SolidSegmentRange>::iterator nextWall = f;
	while (x2 >= next(nextWall, 1)->start - 1)
	{
		storeWallRange(seg, nextWall->end + 1, next(nextWall, 1)->start - 1, tov1x, tov2x, tov1z, tov2z); // partialy clipped by other walls, store each fragment
		if (x2 > (++nextWall)->end) continue;
		if (!solid) return;
		f->end = nextWall->end;
		solidWallRanges.erase(++f, ++nextWall);
		return;
	}
	storeWallRange(seg, nextWall->end + 1, x2, tov1x, tov2x, tov1z, tov2z);
	if (!solid) return;
	f->end = x2;
	if (nextWall != f) solidWallRanges.erase(++f, ++nextWall);
}

void ViewRenderer::storeWallRange(const Seg &seg, int x1, int x2, float ux1, float ux2, float z1, float z2)
{
	const int16_t flags = seg.linedef->flags;
	const float roomHeight = seg.rSector->ceilingHeight - seg.rSector->floorHeight;
	const float lrFloor = seg.lSector ? seg.lSector->floorHeight - seg.rSector->floorHeight : 0;
	const float rlCeiling = seg.lSector ? seg.rSector->ceilingHeight - seg.lSector->ceilingHeight : 0;
	const float tdX = seg.sidedef->dx + seg.offset, tdY = seg.sidedef->dy;
	const float sinv = view.sina, cosv = view.cosa;
	const float seglen = seg.len;
	const float distanceToNormal = (z1 * ux2 - ux1 * z2);
	const float idistanceToNormal = 1.0 / distanceToNormal; // Distance from origin to rotated wall segment
	const float zscalar = -distancePlayerToScreen * distanceToNormal;
	const float uA = distancePlayerToScreen * (ux1 + z1) * seglen, uB = -z1 * seglen, uC = -distancePlayerToScreen * (ux2 - ux1 + z2 - z1), uD = z2 - z1;
	const float dx = uD * idistanceToNormal, x1z = uC * idistanceToNormal + x1 * dx;

	const float vG = distancePlayerToScreen * (view.z - seg.rSector->floorHeight), vH = distancePlayerToScreen * (seg.rSector->ceilingHeight - view.z);
	const float vA = cosv - sinv, vB = 2 * sinv * invRenderWidth, vC = view.x - 1, vD = -cosv - sinv, vE = 2 * cosv * invRenderWidth, vF = -view.y;

	const float dyCeiling = (seg.rSector->ceilingHeight - view.z) * dx;
	const float dyFloor = (seg.rSector->floorHeight - view.z) * dx;
	const float dyUpper = seg.lSector ? (seg.lSector->ceilingHeight - view.z) * dx : 0;
	const float dyLower = seg.lSector ? (seg.lSector->floorHeight - view.z) * dx : 0;
	const float dSkyAng = invRenderWidth;

	const float horizon = halfRenderHeight + view.pitch * halfRenderHeight;

	float yCeiling = horizon + (seg.rSector->ceilingHeight - view.z) * x1z;
	float yFloor = horizon + (seg.rSector->floorHeight - view.z) * x1z;
	float yUpper = seg.lSector ? horizon + (seg.lSector->ceilingHeight - view.z) * x1z : 0;
	float yLower = seg.lSector ? horizon + (seg.lSector->floorHeight - view.z) * x1z : 0;
	float skyAng = x1 * dSkyAng - 2 * view.angle / M_PI;
	
	for (int x = x1; x <= x2; x++)
	{
		const float iz = 1.f / (uC + x * uD);
		const float z = zscalar * iz;
		const float u = (uA + x * uB) * iz + tdX;
		int light = light_offset + seg.rSector->lightlevel * sector_light_scale +  z * light_depth;
		const uint8_t *lut = lights[clamp(light, 0, 31)];

		auto DrawTexture = [&](const std::vector<const Texture *> &textures, int from, int to, float a, float b, float dv, int stage) {
			if (!textures.size()) return;
			const Texture *texture = textures[texframe % textures.size()];
			if (!texture || to <= from) return;
			dv /= (b - a);
			float v = -a * dv;
			if (stage == 0 && !(flags & kUpperTextureUnpeg)) v = -b * dv;// top
			if (stage == 1 && (flags & kLowerTextureUnpeg)) v = -yFloor * dv; // middle
			if (stage == 2 && (flags & kLowerTextureUnpeg)) v = -yCeiling * dv; // bottom
			v += tdY;
			for (int y = from; y < to; y++) { screenBuffer[rowlen * y + x] = lut[texture->pixel(u, v + y * dv) & 255]; }
		};

		auto DrawSky = [&](const Texture *sky, int from, int to) {
			int tx = (skyAng - floor(skyAng)) * sky->width;
			if (tx == sky->width) tx = 0;
			for (int i = std::max(0, from); i < std::min(to, renderHeight); i++)
			{
				float ty = clamp((i - horizon + halfRenderHeight) * sky->height * invRenderHeight, -1.f, sky->height - 1.f);
				screenBuffer[rowlen * i + x] = lights[0][sky->pixel((ty < 0) ? sky->width / 2 : tx, std::max(ty, 0.f))];
			}
		};

		auto DrawFloor = [&](const std::vector<const Flat *> &flats, int from, int to) {
			const Flat *flat = flats[texframe % flats.size()];
			from = std::max((int)horizon, from);
			to = std::min(to, renderHeight);
			for (int i = from; i < to; i++)
			{
				float z = vG / std::max(i - horizon, 0.1f);
				int light = light_offset + seg.rSector->lightlevel * sector_light_scale + z * light_depth;
				screenBuffer[i * rowlen + x] = lights[clamp(light, 0, 31)][flat->pixel(z * (vA + vB * x) + vC, z * (vD + vE * x) + vF)];
			}
		};

		auto DrawCeiling = [&](const std::vector<const Flat *> &flats, int from, int to) {
			if (seg.rSector->sky)	DrawSky(seg.rSector->sky, from, to);
			else
			{
				const Flat *flat = flats[texframe % flats.size()];
				from = std::max(0, from);
				to = std::min(to, (int)horizon);
				for (int i = from; i < to; i++)
				{
					float z = vH / (horizon - i);
					int light = light_offset + seg.rSector->lightlevel * sector_light_scale + z * light_depth;
					screenBuffer[i * rowlen + x] = lights[clamp(light, 0, 31)][flat->pixel(z * (vA + vB * x) + vC, z * (vD + vE * x) + vF)];
				}
			}
		};
				
		// If we're above the ceiling or below the floor we can't see it, so it gets no rows.
		int CurrentCeilingEnd = (vH < 0 && !seg.rSector->sky) ? ceilingClipHeight[x] : std::max(yCeiling, (float)ceilingClipHeight[x]);
		int CurrentFloorStart = (vG < 0) ? floorClipHeight[x] : std::min(yFloor, (float)floorClipHeight[x]);
		int ceilbot = std::min(CurrentCeilingEnd, CurrentFloorStart), floortop = std::max(CurrentFloorStart, ceilingClipHeight[x]);
		int midtop = std::max(std::max(0, ceilbot), ceilingClipHeight[x]), midbot = std::min(floortop, renderHeight);
		
		DrawFloor(seg.rSector->floortexture, floortop, floorClipHeight[x]);
		DrawCeiling(seg.rSector->ceilingtexture, std::max(0, ceilingClipHeight[x]), ceilbot);

		if (seg.lSector)
		{
			int upper = std::min((float)CurrentFloorStart, yUpper), lower = std::max(yLower, (float)ceilingClipHeight[x]);
			if (seg.sidedef->middletexture.size() && midtop < midbot && yFloor > yCeiling)
			{
				int top = std::max(std::max(upper, ceilbot), 0), bot = std::min(std::min(lower, floortop), renderHeight);
				const Texture *tex = seg.sidedef->middletexture[texframe % seg.sidedef->middletexture.size()];
				float dv = z * invRenderWidth * 2;
				float v = -std::max(yUpper, yCeiling) * dv;
				if (flags & kLowerTextureUnpeg) v = tex->height -std::min(yLower, yFloor) * dv;
				int col, yoffset, texu = ((int)u) % tex->width; if (texu < 0) texu += tex->width;
				const Patch *p;
				if ((p = tex->getPatchForColumn(texu, col, yoffset)))
					renderLaters[x].push_back({p, col, top, bot,  v + top * dv + tdY - yoffset, dv, z, lut});
			}

			if (seg.lSector->sky) DrawSky(seg.lSector->sky, ceilbot, upper);
			else if (seg.sidedef->uppertexture.size()) DrawTexture(seg.sidedef->uppertexture, ceilbot, upper, yCeiling, yUpper, rlCeiling, 0);
			if (seg.sidedef->lowertexture.size()) DrawTexture(seg.sidedef->lowertexture, lower, floortop, yLower, yFloor, lrFloor, 2);
			mark(x, 0, std::max(yCeiling, yUpper), z);
			mark(x, std::min(yFloor, yLower), renderHeight, z);
			ceilingClipHeight[x] = std::max(CurrentCeilingEnd, upper);
			floorClipHeight[x] = std::min(CurrentFloorStart, lower);
		}
		else
		{
			DrawTexture(seg.sidedef->middletexture, midtop, midbot, yCeiling, yFloor, roomHeight, 1);
			mark(x, 0, renderHeight, z);
			ceilingClipHeight[x] = renderHeight;
			floorClipHeight[x] = -1;
		}
		yUpper += dyUpper;
		yLower += dyLower;
		yCeiling += dyCeiling;
		yFloor += dyFloor;
		skyAng += dSkyAng;
	}
}


void ViewRenderer::updatePlayerSubSectorHeight()
{
	view.z = 41 + sectorAt(view)->floorHeight;
}

Sector *ViewRenderer::sectorAt(const Viewpoint &v) const
{
	int subsector = (int)(nodes.size() - 1);
	while (!(subsector & kSubsectorIdentifier)) subsector = isPointOnLeftSide(v, subsector) ? nodes[subsector].lChild : nodes[subsector].rChild;
	return segs[subsectors[subsector & (~kSubsectorIdentifier)].firstSeg].rSector;
}


void ViewRenderer::renderBSPNodes(int iNodeID)
{
	if (iNodeID & kSubsectorIdentifier) // Masking all the bits exipt the last one to check if this is a subsector
	{
		iNodeID &= ~kSubsectorIdentifier;
		for (int i = 0; i < subsectors[iNodeID].numSegs; i++) addWallInFOV(segs[subsectors[iNodeID].firstSeg + i]);
		return;
	}
	const bool left = isPointOnLeftSide(view, iNodeID);
	renderBSPNodes(left ? nodes[iNodeID].lChild : nodes[iNodeID].rChild);
	renderBSPNodes(left ? nodes[iNodeID].rChild : nodes[iNodeID].lChild);
}

bool ViewRenderer::isPointOnLeftSide(const Viewpoint &v, int node) const { return (v.x - nodes[node].x) * nodes[node].dy <= (v.y - nodes[node].y) * nodes[node].dx; }

struct WADPatchHeader { uint16_t width, height; int16_t leftOffset, topOffset; };
Patch::Patch(const char *_name, const uint8_t *ptr) : name(_name), cols(((WADPatchHeader*)ptr)->width)
, width(((WADPatchHeader*)ptr)->width), height(((WADPatchHeader*)ptr)->height), xoffset(((WADPatchHeader*)ptr)->leftOffset), yoffset(((WADPatchHeader*)ptr)->topOffset)
{
	for (int i = 0; i < width; ++i) for (int off = ((uint32_t*)(ptr))[i + 2]; ptr[off] != 0xff; off += ptr[off + 1] + 4) cols[i].push_back({ptr[off], ptr[off + 1], ptr + off + 3});
}

void Patch::render(uint8_t *buf, int rowlen, int screenx, int screeny, const uint8_t *lut, float scale) const
{
	buf += rowlen * screeny + screenx;
	for (int x = 0, tox = 0; x < width; x++)
		while (tox < (x + 1) * scale)
		{
			for (const colData &c : cols[x])
			{
				int y = (c.top < 0) ? -c.top : 0, sl = floor(scale * (c.top + y)), el = floor((c.length - y) * scale) + sl;
				for (int i = 0, to = 0; to < std::max(el - sl, 0) && i < c.length; i++) while (to < (i + 1) * scale && to < std::max(el - sl, 0)) buf[tox + (sl + to++) * rowlen] = lut[c.data[i + y]];
			}
			tox++;
		}
}

void Patch::composeColumn(uint8_t *buf, int iHeight, int x, int yOffset) const {
	for (const colData &c : cols[x])
	{
		int y = std::max(yOffset + c.top, 0), iMaxRun = c.length + std::min(yOffset + c.top, 0);
		iMaxRun = std::min(iHeight - y, iMaxRun); if (iMaxRun > 0) memcpy(buf + y, c.data, iMaxRun);
	}
}

Texture::Texture(const char *_name, const uint8_t *ptr, WADLoader *wad) : name(_name)
{
	struct WADTextureData { char textureName[8]; uint32_t alwayszero; uint16_t width, height; uint32_t alwayszero2; uint16_t patchCount; };
	WADTextureData *textureData = (WADTextureData*)ptr;
	struct WADTexturePatch { int16_t dx, dy; uint16_t pnameIndex, alwaysone, alwayszero; };
	WADTexturePatch *texturePatch = (WADTexturePatch*)(ptr + 22);

	width = textureData->width;
	height = textureData->height;
	cols.resize(width);

	for (int i = 0; i < textureData->patchCount; ++i)
	{
		const Patch *patch = wad->getPatch(texturePatch[i].pnameIndex); // Get the patch
		for (int x = std::max(texturePatch[i].dx, (int16_t)0); x < std::min(width, texturePatch[i].dx + patch->width); x++)
		{
			if (cols[x].patch)	// This column already has something in
			{
				if (!cols[x].overlap.size())	// Need to render off what's in there!
				{
					cols[x].overlap.resize(height);
					cols[x].patch->composeColumn(cols[x].overlap.data(), height, cols[x].x, cols[x].dy);
				}
				patch->composeColumn(cols[x].overlap.data(), height, x - texturePatch[i].dx, texturePatch[i].dy);	// Render your goodies on top.
			}
			else cols[x] = { x - texturePatch[i].dx, texturePatch[i].dy, patch, std::vector<uint8_t>()};	// Save this as the handler for this column.
		}
	}
}

WADLoader::WADLoader(const char *filename)
{
   FILE *f = fopen(filename, "rb");
   if (!f) return;
   fseek(f, 0, SEEK_END);
   size_t length = ftell(f);
   fseek(f, 0, SEEK_SET);
   data = new uint8_t[length];
   fread(data, 1, length, f);
   fclose(f);

   numLumps = ((const uint32_t*)data)[1];
   dirs = (const Directory*)(data + ((const uint32_t*)data)[2]);

   int npnames = findLumpByName("PNAMES");
   const char *pn = (const char *)(data + dirs[npnames].lumpOffset);
   int32_t count = *(int32_t*)pn;
   for (int i = 0; i < count; ++i) pnames.push_back(pn + 4 + 8 * i);
   
   int cycle = -1;
   const char *toload[2] = {"TEXTURE1", "TEXTURE2"};
   static const char *specialtextures[kNumTextureCycles][2] = { {"BLODGR1", "BLODGR4"}, {"BLODRIP1", "BLODRIP4"}, {"FIREBLU1", "FIREBLU2"}, {"FIRELAV3", "FIRELAVA"},
	   {"FIREMAG1", "FIREMAG3"}, {"FIREWALA", "FIREWALL"}, {"GSTFONT1", "GSTFONT3"}, {"ROCKRED1", "ROCKRED3"}, {"SLADRIP1", "SLADRIP3"}, {"BFALL1", "BFALL4"},
	   {"SFALL1", "SFALL4"}, {"WFALL1", "WFALL4"}, {"DBRAIN1", "DBRAIN4"} }; // From UDS1.666.

   for (int i = 0; i < 2; i++)
   {
	   int n = findLumpByName(toload[i]);
	   if (n == -1) continue;
	   const uint8_t *lump = data + dirs[n].lumpOffset;
	   if (!dirs[n].lumpSize) continue;
	   
	   const int32_t *asint = (const int32_t*)lump;
	   int32_t numTextures = asint[0];
	   for (int j = 0; j < numTextures; j++)
	   {
		   const char *name = (const char *)lump + asint[j + 1];
		   for (int k = 0; cycle == -1 && k < kNumTextureCycles; k++) if (!strncasecmp(name, specialtextures[k][0], 8)) cycle = k;
		   textures.push_back(new Texture(name, lump + asint[j + 1], this));
		   if (cycle != -1) texturecycles[cycle].push_back(textures[textures.size() - 1]);
		   for (int k = 0; cycle != -1 && k < kNumTextureCycles; k++) if (!strncasecmp(name, specialtextures[k][1], 8)) cycle = -1;
	   }
   }
   
   static const char *specialflats[kNumFlatCycles][2] = {{"NUKAGE1", "NUKAGE3"}, {"FWATER1", "FWATER4"}, {"SWATER1", "SWATER4"}, {"LAVA1", "LAVA4"},
	   {"BLOOD1", "BLOOD3"}, {"RROCK05", "RROCK08"}, {"SLIME01", "SLIME04"}, {"SLIME05", "SLIME08"}, {"SLIME09", "SLIME12"}}; // From UDS1.666.

   cycle = -1;
   for (int flat = findLumpByName("F_START") + 1; strncasecmp(dirs[flat].lumpName, "F_END", 8); flat++)
   {
	   if (dirs[flat].lumpSize != 4096) continue;
	   const char *name = dirs[flat].lumpName;	// THIS GOES IN
	   for (int k = 0; cycle == -1 && k < kNumFlatCycles; k++) if (!strncasecmp(name, specialflats[k][0], 8)) cycle = k;
	   flats.push_back(new Flat(name, data + dirs[flat].lumpOffset));
	   if (cycle != -1) flatcycles[cycle].push_back(flats[flats.size() - 1]);
	   for (int k = 0; cycle != -1 && k < kNumFlatCycles; k++) if (!strncasecmp(name, specialflats[k][1], 8)) cycle = -1;
   }
}

WADLoader::~WADLoader() { delete[] data; for (Patch *p : patches) delete p; for (Texture *t : textures) delete t; for (Flat *f : flats) delete f; }

std::vector<uint8_t> WADLoader::getLumpNamed(const char *name, size_t after) const {
	int id = findLumpByName(name, after); return (id == -1) ? std::vector<uint8_t>() : std::vector<uint8_t>(data + dirs[id].lumpOffset, data + dirs[id].lumpOffset + dirs[id].lumpSize);
}
int WADLoader::findLumpByName(const char *lumpName, size_t after) const {
	for (size_t i = after; i < numLumps; ++i) if (!strncasecmp(dirs[i].lumpName, lumpName, 8)) return (int)i; return -1;
}
const std::vector<const char*> WADLoader::getPatchesStartingWith(const char *name) {
	std::vector<const char*> all; for (int i = 0; i < numLumps; i++) if (!strncasecmp(name, dirs[i].lumpName, 4)) all.push_back(dirs[i].lumpName); return all;
}
const Patch *WADLoader::getPatch(const char *name) {
	for (const Patch *p : patches) if (!strncasecmp(name, p->name, 8)) return p;
	int n = findLumpByName(name); if (n == -1 || !dirs[n].lumpSize) {assert(0); return nullptr;}
	patches.push_back(new Patch(dirs[n].lumpName, data + dirs[n].lumpOffset)); return patches[patches.size() - 1];
}
std::vector<const Texture *> WADLoader::getTexture(const char *name) const {
	if (!strncasecmp(name, "-", 2)) return {};
	for (const Texture *t : textures) if (!strncasecmp(name, t->name, 8)) {for (int i = 0; i < kNumTextureCycles; i++) { for (const Texture *tt : texturecycles[i]) if (tt == t) return texturecycles[i]; } return {t};}
	assert(0); return {};
}
std::vector<const Flat *> WADLoader::getFlat(const char *name) const {
	for (const Flat *f : flats) if (!strncasecmp(name, f->name, 8)) { for (int i = 0; i < kNumFlatCycles; i++) {for (const Flat *ff : flatcycles[i]) if (ff == f) return flatcycles[i];} return {f}; }
	assert(0); return {};
}
