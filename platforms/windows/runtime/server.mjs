import { createServer } from "node:http";
import { copyFile, lstat, mkdir, open, readFile, readdir, realpath, rename, stat, unlink } from "node:fs/promises";
import { extname, isAbsolute, join, relative, resolve, sep } from "node:path";
import { randomUUID } from "node:crypto";
import { constants, createReadStream, createWriteStream } from "node:fs";
import { finished } from "node:stream/promises";
import { createRequire } from "module";
import { createInflateRaw } from "node:zlib";
// platforms/mods/resources.ts
var fontExtensions = /* @__PURE__ */ new Set([
	".ttf",
	".otf",
	".woff",
	".woff2"
]);
var types = {
	".ttf": "font/ttf",
	".otf": "font/otf",
	".woff": "font/woff",
	".woff2": "font/woff2",
	".json": "application/json",
	".png": "image/png",
	".jpg": "image/jpeg",
	".webp": "image/webp",
	".svg": "image/svg+xml",
	".glb": "model/gltf-binary",
	".gltf": "model/gltf+json",
	".ogg": "audio/ogg",
	".mp3": "audio/mpeg",
	".wav": "audio/wav"
};
var ModResourceService = class {
	directory;
	files = /* @__PURE__ */ new Map();
	fonts = [];
	constructor(directory) {
		this.directory = resolve(directory);
	}
	async initialize() {
		await mkdir(this.directory, { recursive: true });
		this.files.clear();
		this.fonts = [];
		const walk = async (directory) => {
			const entries = await readdir(directory, { withFileTypes: true });
			for (const entry of entries.sort((a, b) => a.name.localeCompare(b.name))) {
				if (entry.name.startsWith(".") || entry.isSymbolicLink()) continue;
				const file = resolve(directory, entry.name);
				if (entry.isDirectory()) await walk(file);
				else if (entry.isFile()) this.files.set(relative(this.directory, file).split(sep).join("/"), file);
			}
		};
		await walk(this.directory);
		let definitions = {};
		const manifest = this.files.get("fonts/fonts.json");
		if (manifest) try {
			const data = JSON.parse(await readFile(manifest, "utf8"));
			definitions = Object.fromEntries(data.fonts.map((font) => [font.file, font]));
		} catch (error) {
			console.warn("字体 mod 清单无效", error);
		}
		for (const path of this.files.keys()) {
			if (!path.startsWith("fonts/") || !fontExtensions.has(extname(path).toLowerCase())) continue;
			const file = path.slice(6);
			const definition = definitions[file] ?? {};
			const id = definition.id ?? `mod:${file}`;
			const family = definition.family ?? `Mod ${file}`;
			const label = definition.label ?? file.replace(/\.(ttf|otf|woff2?)$/i, "");
			if (typeof id !== "string" || !/^(song|round|mod:[^\x00-\x1f]{1,200})$/.test(id) || typeof family !== "string" || !/^[^"\\\x00-\x1f]{1,200}$/.test(family) || typeof label !== "string" || this.fonts.some((font) => font.id === id)) continue;
			this.fonts.push({
				id,
				family,
				label,
				url: this.url(path)
			});
		}
	}
	url(path) {
		return "/api/mods/resources/" + path.split("/").map(encodeURIComponent).join("/");
	}
	catalog() {
		return {
			resources: [...this.files.keys()].map((path) => ({
				path,
				url: this.url(path)
			})),
			fonts: [...this.fonts]
		};
	}
	async read(path) {
		const file = this.files.get(path);
		if (!file) return void 0;
		const inside = relative(await realpath(this.directory), await realpath(file));
		if (inside.startsWith("..") || isAbsolute(inside)) return void 0;
		return readFile(file);
	}
};
function modResourceMiddleware(service) {
	return (request, response, next) => {
		const pathname = (request.url ?? "").split("?")[0];
		if (pathname !== "/api/mods" && !pathname.startsWith("/api/mods/")) {
			next();
			return;
		}
		(async () => {
			if (request.method !== "GET" && request.method !== "HEAD") {
				response.writeHead(405, { Allow: "GET, HEAD" }).end();
				return;
			}
			let body;
			let type = "application/json; charset=utf-8";
			if (pathname === "/api/mods") body = JSON.stringify(service.catalog());
			else if (pathname.startsWith("/api/mods/resources/")) {
				const path = decodeURIComponent(pathname.slice(20));
				body = await service.read(path);
				type = types[extname(path).toLowerCase()] ?? "application/octet-stream";
			}
			if (body === void 0) {
				response.writeHead(404).end();
				return;
			}
			response.writeHead(200, {
				"Content-Type": type,
				"Content-Length": Buffer.byteLength(body),
				"Cache-Control": "no-store",
				"X-Content-Type-Options": "nosniff"
			});
			response.end(request.method === "HEAD" ? void 0 : body);
		})().catch((error) => {
			const status = error instanceof URIError ? 400 : 404;
			if (!response.headersSent) response.writeHead(status);
			response.end();
		});
	};
}
function renName(value, fallback = "赤") {
	if (value === void 0) return fallback;
	if (typeof value !== "string" || value.length > 40 || /[\x00-\x1f\x7f]/.test(value)) throw new Error("人名无效（最多 40 个字符）。");
	return value.trim() || fallback;
}
// src/core/math/Color.ts
function normalizeHex(value, options = {}) {
	if (typeof value !== "string") return null;
	const hex = value.startsWith("#") ? value.slice(1) : options.allowBare ? value : "";
	if (/^[0-9a-fA-F]{6}$/.test(hex)) return "#" + hex;
	if (options.allowShort !== false && /^[0-9a-fA-F]{3}$/.test(hex)) return "#" + [...hex].map((c) => c + c).join("");
	return null;
}
// src/systems/world/artificial/PlayerFaction.ts
var DEFAULT_PLAYER_FACTION = Object.freeze({
	spawnAsFlagLand: true,
	name: "缀红",
	mainColor: "#CB3A56",
	trimColor: "#5d3f51"
});
function hexColor(value) {
	const hex = normalizeHex(typeof value === "string" ? value.trim() : value);
	if (hex === null) throw new Error("颜色需为 #RGB 或 #RRGGBB。");
	return hex;
}
function playerFactionOptions(value) {
	if (!value || typeof value !== "object") throw new Error("己方阵营设置无效。");
	const v = value;
	if (typeof v.spawnAsFlagLand !== "boolean") throw new Error("己方出生设置无效。");
	return {
		spawnAsFlagLand: v.spawnAsFlagLand,
		name: renName(v.name, DEFAULT_PLAYER_FACTION.name),
		mainColor: hexColor(v.mainColor),
		trimColor: hexColor(v.trimColor)
	};
}
// src/entities/PlayerProfile.ts
var DEFAULT_PLAYER_PROFILE = Object.freeze({
	name: "赤",
	heightCm: 170,
	mainColor: "#CB3A56",
	trimColor: "#5d3f51"
});
function profileHeightRange(mode = "leisure") {
	return mode === "survival" ? {
		min: 64,
		max: 256
	} : {
		min: 8,
		max: 1024
	};
}
function playerProfile(value = DEFAULT_PLAYER_PROFILE, mode = "leisure") {
	if (!value || typeof value !== "object") throw new Error("档案无效。");
	const profile = value;
	const heightCm = profile.heightCm ?? 170;
	const { min, max } = profileHeightRange(mode);
	if (!Number.isFinite(heightCm) || heightCm < min || heightCm > max) throw new Error(`身高需在 ${min}～${max} cm 之间。`);
	return {
		name: renName(profile.name),
		heightCm,
		mainColor: hexColor(profile.mainColor ?? DEFAULT_PLAYER_PROFILE.mainColor),
		trimColor: hexColor(profile.trimColor ?? DEFAULT_PLAYER_PROFILE.trimColor)
	};
}
// src/systems/world/artificial/ArtificialSettings.ts
var DEFAULT_ARTIFICIAL = Object.freeze({
	enabled: false,
	initialCivilizationLimit: 8,
	expansion: 1,
	evolution: 1,
	independence: false
});
function normalizeArtificial(value = DEFAULT_ARTIFICIAL) {
	if (!value || typeof value !== "object") throw new Error("人工区块设置无效。");
	const v = value;
	if (typeof v.enabled !== "boolean" || typeof v.independence !== "boolean" || [v.expansion, v.evolution].some((n) => !Number.isFinite(n) || n < 0 || n > 4 || !Number.isInteger(n * 4)) || v.evolution > v.expansion) throw new Error("人工区块速度须为 0 或 ×0.25～×4，进化不可快于扩张。");
	const initialCivilizationLimit = v.initialCivilizationLimit === void 0 ? DEFAULT_ARTIFICIAL.initialCivilizationLimit : v.initialCivilizationLimit;
	if (!Number.isInteger(initialCivilizationLimit) || initialCivilizationLimit < 0 || initialCivilizationLimit > 256) throw new Error("初始文明上限须为0～256的整数。");
	return {
		enabled: v.enabled,
		initialCivilizationLimit,
		expansion: v.expansion,
		evolution: v.evolution,
		independence: v.enabled && v.evolution > 0 && v.independence
	};
}
// src/systems/world/planet-macro/Settings.ts
var MACRO_TERRAIN_PROFILES = [
	"balanced",
	"archipelago",
	"mountains",
	"rift"
];
var MACRO_CLIMATE_PROFILES = ["wind-field"];
// src/systems/world/WorldSettings.ts
/** 顺序固定为由热到冷 */
var DEFAULT_CLIMATE_WEIGHTS = [
	20,
	20,
	20,
	20,
	20
];
var DEFAULT_PLANET = {
	map: "procedural",
	poleTemperature: -25,
	equatorTemperature: 30,
	monsoonDirection: 90,
	equatorChunks: 128e3,
	tectonicActivity: 5
};
/** 宏观星球默认生成参数 */
var DEFAULT_GENERATION = {
	terrainRule: "planet-macro",
	macroColumns: 512,
	macroTerrain: "balanced",
	macroClimate: "wind-field",
	mode: "planet",
	planet: DEFAULT_PLANET,
	landRatio: .3,
	precipitation: 1
};
/** 归一化生成参数，仅收宏观星球 */
function normalizeGeneration(value = DEFAULT_GENERATION) {
	if (!value || typeof value !== "object") throw new Error("地形生成规则无效。");
	const g = value;
	if (g.terrainRule === "planet-v1013") throw Error("星球1013规则已退役；请创建新的宏观星球。");
	if (g.hydrology !== void 0 || g.templateRecipe !== void 0) throw Error("轻量湖海规则已退役；请创建新的宏观星球。");
	if (g.terrainRule !== void 0 && g.terrainRule !== "planet-macro") throw Error("地形生成规则无效：当前版本仅支持宏观星球。");
	if (g.mode !== void 0 && g.mode !== "planet") throw Error("地形生成规则无效：当前版本仅支持宏观星球。");
	const p = g.planet;
	if (!p) throw new Error("星球地图无效。");
	if (p.map !== "procedural") throw new Error("预制地球规则已退役；当前版本仅支持自然星球。");
	if (![p.poleTemperature, p.equatorTemperature].every((t) => typeof t === "number" && Number.isFinite(t) && t >= -100 && t <= 100)) throw new Error("极点与赤道温度须在 −100～100 °C 之间。");
	if (typeof p.monsoonDirection !== "number" || !Number.isFinite(p.monsoonDirection) || p.monsoonDirection < 0 || p.monsoonDirection >= 360) throw new Error("季风方向须在 0～359° 之间（风吹向的方向）。");
	if (!Number.isInteger(p.equatorChunks) || p.equatorChunks < 256 || p.equatorChunks > 64e4 || p.equatorChunks % 4 !== 0) throw new Error("赤道长度须为 256～640000 区块，且是 4 的倍数。");
	const tectonicActivity = p.tectonicActivity === void 0 ? DEFAULT_PLANET.tectonicActivity : p.tectonicActivity;
	if (!Number.isInteger(tectonicActivity) || tectonicActivity < 0 || tectonicActivity > 9) throw new Error("板块活动度须为 0～9 的整数。");
	const landRatio = g.landRatio === void 0 ? .3 : g.landRatio;
	if (typeof landRatio !== "number" || !Number.isFinite(landRatio) || landRatio < 0 || landRatio > 1 || Math.abs(landRatio * 10 - Math.round(landRatio * 10)) > 1e-8) throw new Error("陆占比须为 0～1，步进为 0.1。");
	const precipitation = g.precipitation === void 0 ? 1 : g.precipitation;
	if (typeof precipitation !== "number" || !Number.isFinite(precipitation) || precipitation < 0 || precipitation > 2 || Math.abs(precipitation * 4 - Math.round(precipitation * 4)) > 1e-8) throw new Error("降水倍率须为0～2，步进0.25。");
	const macroColumns = g.macroColumns ?? 1024;
	if (!Number.isInteger(macroColumns) || macroColumns < 64 || macroColumns > 1024 || macroColumns % 4) throw Error("宏观网格须为64～1024列且是4的倍数");
	if (p.equatorChunks / macroColumns < 64) throw Error("宏观星球最低尺度为64区块/粗格");
	const macroTerrain = g.macroTerrain ?? "balanced";
	if (!MACRO_TERRAIN_PROFILES.includes(macroTerrain)) throw Error("宏观地形配方无效");
	const macroClimate = g.macroClimate ?? "wind-field";
	if (!MACRO_CLIMATE_PROFILES.some((profile) => profile === macroClimate)) throw Error("宏观气候规则无效");
	return {
		mode: "planet",
		terrainRule: "planet-macro",
		macroColumns,
		macroTerrain,
		macroClimate,
		planet: {
			...p,
			tectonicActivity
		},
		landRatio,
		precipitation,
		artificial: normalizeArtificial(g.artificial)
	};
}
function normalizeClimateWeights(value) {
	if (!Array.isArray(value) || value.length !== 5 || value.some((v) => typeof v !== "number" || !Number.isFinite(v) || v < 0)) throw new Error("请填写五个非负的气候权重。");
	const sum = value.reduce((a, b) => a + b, 0);
	if (!Number.isFinite(sum) || sum <= 0) throw new Error("至少一种气候的权重必须大于 0。");
	return value.map((v) => v / sum);
}
// src/core/WorldRule.ts
/** 宏观星球当前规则身份 */
var MACRO_RULE_ID = Object.freeze({
	generator: "planet-macro",
	skeleton: 4,
	detail: 4,
	chunk: 4
});
var PATTERN = /^([a-z][a-z0-9-]*)\.(\d+)\.(\d+)\.(\d+)$/;
/** 序列化规则身份 */
function formatRuleId(id) {
	return `${id.generator}.${id.skeleton}.${id.detail}.${id.chunk}`;
}
/** 解析规则身份，非法返回 null */
function parseRuleId(value) {
	if (typeof value !== "string") return null;
	const m = PATTERN.exec(value);
	if (!m) return null;
	const [, generator, skeleton, detail, chunk] = m;
	const nums = [
		Number(skeleton),
		Number(detail),
		Number(chunk)
	];
	if (nums.some((n) => !Number.isSafeInteger(n) || n < 0)) return null;
	return {
		generator,
		skeleton: nums[0],
		detail: nums[1],
		chunk: nums[2]
	};
}
/** 当前版本的规则身份字符串 */
var CURRENT_RULE_ID = formatRuleId(MACRO_RULE_ID);
/** 单次抓取判定，支持按层降级 */
function checkRuleId(saved) {
	if (saved === void 0 || saved === null) return {
		kind: "reject",
		reason: "此存档来自旧版生成规则（无版本标识），当前版本不再载入。请使用种子新建世界。"
	};
	const id = parseRuleId(saved);
	if (!id) return {
		kind: "reject",
		reason: `存档的生成规则版本无法识别：${String(saved)}`
	};
	if (id.generator !== MACRO_RULE_ID.generator) return {
		kind: "reject",
		reason: `存档使用 ${id.generator} 生成器，当前版本仅支持 ${MACRO_RULE_ID.generator}。`
	};
	if (id.skeleton !== MACRO_RULE_ID.skeleton) return {
		kind: "reject",
		reason: `全球骨架版本不符（存档 ${id.skeleton}，当前 ${MACRO_RULE_ID.skeleton}）。请使用种子新建世界。`
	};
	if (id.detail > MACRO_RULE_ID.detail || id.chunk > MACRO_RULE_ID.chunk) return {
		kind: "reject",
		reason: `存档由更新的版本生成（${formatRuleId(id)}），请更新游戏后再载入。`
	};
	if (id.detail !== MACRO_RULE_ID.detail) return {
		kind: "detail-stale",
		saved: id
	};
	if (id.chunk !== MACRO_RULE_ID.chunk) return {
		kind: "chunk-stale",
		saved: id
	};
	return { kind: "match" };
}
var claimKey = (cx, cz) => `${cx},${cz}`;
function parseArtificialState(value) {
	if (value === void 0) return void 0;
	const fail = () => {
		throw new Error("存档中的人工领地数据无效。");
	};
	if (!value || typeof value !== "object") return fail();
	const s = value;
	if (s.initialPlacementDone !== void 0 && typeof s.initialPlacementDone !== "boolean") return fail();
	if (!Number.isFinite(s.epochUnixMs) || Math.abs(s.epochUnixMs) > 864e13 || !Number.isSafeInteger(s.lastDay) || !Array.isArray(s.territories) || !Array.isArray(s.claims)) return fail();
	const coord = (n) => Number.isInteger(n) && Math.abs(n) <= 1e7;
	const integer = (n) => Number.isSafeInteger(n) && n >= 0;
	const discoveredTiles = s.discoveredTiles ?? [];
	if (!Array.isArray(discoveredTiles) || discoveredTiles.length > 1e5 || discoveredTiles.some((p) => !Array.isArray(p) || p.length !== 2 || !p.every(coord))) return fail();
	const ids = /* @__PURE__ */ new Set(), cells = /* @__PURE__ */ new Set();
	const territories = s.territories.map((t) => {
		if (!t || !/^[0-9a-f]{16}$/.test(t.id) || ids.has(t.id) || !/^#[0-9a-f]{6}$/i.test(t.mainColor) || !/^#[0-9a-f]{6}$/i.test(t.trimColor) || !coord(t.cx) || !coord(t.cz) || !Number.isFinite(t.bornYear) || t.bornYear < 0 || !integer(t.level) || !integer(t.expandedSteps)) return fail();
		if (t.name !== void 0 && (typeof t.name !== "string" || !t.name.trim() || t.name.length > 40 || /[\x00-\x1f\x7f]/.test(t.name))) return fail();
		ids.add(t.id);
		return {
			id: t.id,
			...t.name !== void 0 ? { name: t.name } : {},
			mainColor: t.mainColor,
			trimColor: t.trimColor,
			cx: t.cx,
			cz: t.cz,
			bornYear: t.bornYear,
			level: t.level,
			expandedSteps: t.expandedSteps
		};
	});
	const claims = s.claims.map((c) => {
		if (!c || !coord(c.cx) || !coord(c.cz) || !ids.has(c.faction) || c.type !== 9e3 && c.type !== 9001 || !integer(c.step)) return fail();
		const key = claimKey(c.cx, c.cz);
		if (cells.has(key)) return fail();
		cells.add(key);
		return {
			cx: c.cx,
			cz: c.cz,
			type: c.type,
			faction: c.faction,
			step: c.step
		};
	});
	const byCell = new Map(claims.map((c) => [claimKey(c.cx, c.cz), c]));
	for (const t of territories) if (byCell.get(claimKey(t.cx, t.cz))?.faction !== t.id) return fail();
	if (s.playerFactionId !== void 0 && !ids.has(s.playerFactionId)) return fail();
	return {
		...s.initialPlacementDone !== void 0 ? { initialPlacementDone: s.initialPlacementDone } : {},
		...s.discoveredTiles ? { discoveredTiles } : {},
		...s.playerFactionId !== void 0 ? { playerFactionId: s.playerFactionId } : {},
		epochUnixMs: s.epochUnixMs,
		lastDay: s.lastDay,
		territories,
		claims
	};
}
// src/entities/PlayerState.ts
function parsePlayerState(value) {
	if (!value || typeof value !== "object") throw new Error("玩家状态无效。");
	const state = value;
	if (typeof state.name !== "string" || !state.name.trim() || state.name.length > 40 || /[\x00-\x1f\x7f]/.test(state.name) || !Array.isArray(state.factions)) throw new Error("玩家状态无效。");
	const ids = /* @__PURE__ */ new Set();
	const factions = state.factions.map((faction) => {
		if (!faction || typeof faction.id !== "string" || !/^[0-9a-f]{16}$/.test(faction.id) || ids.has(faction.id) || !["owned", "member"].includes(faction.relationship)) throw new Error("玩家阵营状态无效。");
		ids.add(faction.id);
		return {
			id: faction.id,
			relationship: faction.relationship,
			mainColor: hexColor(faction.mainColor),
			trimColor: hexColor(faction.trimColor)
		};
	});
	if (state.activeFactionId !== void 0 && !ids.has(state.activeFactionId)) throw new Error("当前玩家阵营无效。");
	return {
		name: renName(state.name),
		factions,
		...state.activeFactionId !== void 0 ? { activeFactionId: state.activeFactionId } : {}
	};
}
// src/core/MysterySettings.ts
function defaultMysterySettings() {
	return {
		timeSpeed: 72,
		menuAutoPause: false
	};
}
function parseMysterySettings(value) {
	if (value === void 0) return defaultMysterySettings();
	if (!value || typeof value !== "object") throw new Error("玄虚设置无效。");
	const settings = value;
	if (!Number.isFinite(settings.timeSpeed) || settings.timeSpeed < 0 || settings.timeSpeed > 86400 || typeof settings.menuAutoPause !== "boolean") throw new Error("玄虚设置无效。");
	return {
		timeSpeed: settings.timeSpeed,
		menuAutoPause: settings.menuAutoPause
	};
}
// src/core/PlayMode.ts
function parsePlayMode(value) {
	if (value === void 0) return "leisure";
	if (value !== "survival" && value !== "leisure") throw new Error("游戏模式无效。");
	return value;
}
function parseCreationTimeSpeed(value = 72) {
	if (typeof value !== "number" || !Number.isFinite(value) || value < 0 || value > 86400) throw new Error("创建时间流速无效。");
	return value;
}
// src/systems/world/WorldDataStore.ts
function validWorldKey(key) {
	return /^[A-Za-z0-9_-]{1,80}$/.test(key);
}
function validDataKey(key) {
	return /^(hydrology|spawn|weather[a-z]{8}|chunk_-?\d+_-?\d+|preview_-?\d+_-?\d+|atlas_node_-?\d+_-?\d+|exploration)$/.test(key);
}
// src/ui/atlas/layers.mjs
var LAYER_IDS = [
	"civilization",
	"chunks",
	"baseline",
	"daylight",
	"rain",
	"contour",
	"climate",
	"temperature",
	"height",
	"ice",
	"depth"
];
/** 图层顺序即合成顺序：列表在前 = 画在上层 */
var LAYER_DEFS = [
	{
		id: "civilization",
		opacity: true,
		slider: null
	},
	{
		id: "chunks",
		opacity: false,
		slider: null
	},
	{
		id: "baseline",
		opacity: false,
		slider: null
	},
	{
		id: "daylight",
		opacity: true,
		slider: null
	},
	{
		id: "rain",
		opacity: true,
		slider: null
	},
	{
		id: "contour",
		opacity: false,
		slider: null
	},
	{
		id: "climate",
		opacity: true,
		slider: null
	},
	{
		id: "temperature",
		opacity: true,
		slider: null
	},
	{
		id: "height",
		opacity: true,
		slider: null
	},
	{
		id: "ice",
		opacity: false,
		slider: null
	},
	{
		id: "depth",
		opacity: false,
		slider: null
	}
];
var clamp01 = (v) => v < 0 ? 0 : v > 1 ? 1 : v;
var byId = (id) => LAYER_DEFS.find((def) => def.id === id);
/** 默认仅开昼夜光照（50%）与冰层 */
function defaultLayers() {
	return [
		{
			id: "civilization",
			on: false,
			opacity: 1
		},
		{
			id: "chunks",
			on: false,
			opacity: 1
		},
		{
			id: "baseline",
			on: false,
			opacity: 1
		},
		{
			id: "daylight",
			on: true,
			opacity: .5
		},
		{
			id: "rain",
			on: false,
			opacity: .55
		},
		{
			id: "contour",
			on: false,
			opacity: 1
		},
		{
			id: "climate",
			on: false,
			opacity: .5
		},
		{
			id: "temperature",
			on: false,
			opacity: .45
		},
		{
			id: "height",
			on: false,
			opacity: .5
		},
		{
			id: "ice",
			on: true,
			opacity: 1
		},
		{
			id: "depth",
			on: false,
			opacity: 1
		}
	];
}
/** 清理无效项，补齐缺失图层 */
function normalizeLayers(value) {
	const source = Array.isArray(value) ? value : null;
	if (!source) return defaultLayers();
	const defaults = new Map(defaultLayers().map((l) => [l.id, l]));
	const seen = /* @__PURE__ */ new Set(), out = [];
	for (const raw of source) {
		if (!raw || typeof raw !== "object") continue;
		const id = raw.id;
		if (!byId(id) || seen.has(id)) continue;
		seen.add(id);
		const fallback = defaults.get(id);
		out.push({
			id,
			on: raw.on === void 0 ? fallback.on : !!raw.on,
			opacity: clamp01(Number.isFinite(raw.opacity) ? raw.opacity : fallback.opacity)
		});
	}
	for (const [id, fallback] of defaults) if (!seen.has(id)) {
		if (id === "civilization") out.unshift({ ...fallback });
		else out.push({ ...fallback });
	}
	return out;
}
// src/systems/world/WorldSave.ts
function parseWorldSave(text) {
	const result = parseWorldSaveDetailed(text);
	if (!result.save) throw new Error(result.verdict.kind === "reject" ? result.verdict.reason : "存档解析失败。");
	return result.save;
}
/** 解析存档并判定版本降级，不抛错 */
function parseWorldSaveDetailed(text) {
	const defaultVerdict = {
		kind: "reject",
		reason: "存档不是有效的 JSON 文件。"
	};
	let data;
	try {
		data = JSON.parse(text);
	} catch {
		return {
			save: null,
			verdict: defaultVerdict
		};
	}
	const verdict = checkRuleId(data?.ruleVersion);
	if (verdict.kind === "reject") return {
		save: null,
		verdict
	};
	try {
		return {
			save: parseBody(data),
			verdict
		};
	} catch (e) {
		return {
			save: null,
			verdict: {
				kind: "reject",
				reason: e instanceof Error ? e.message : String(e)
			}
		};
	}
}
function parseBody(data) {
	if (!Number.isInteger(data.seed)) throw new Error("存档种子无效。");
	if (data.worldKey !== void 0 && (typeof data.worldKey !== "string" || !validWorldKey(data.worldKey))) throw new Error("世界存储编号无效。");
	let atlasDisplay;
	if (data.atlasDisplay !== void 0) {
		const value = data.atlasDisplay;
		if (!value || typeof value !== "object" || Array.isArray(value)) throw new Error("舆图显示设置无效。");
		const density = Number.isFinite(value.density) ? Math.max(0, Math.min(4, Math.round(value.density))) : 2;
		let layers = [];
		if (value.layers !== void 0) {
			if (!Array.isArray(value.layers) || value.layers.length > 16) throw new Error("舆图图层设置无效。");
			const seen = /* @__PURE__ */ new Set();
			for (const raw of value.layers) {
				if (!raw || typeof raw !== "object") throw new Error("舆图图层设置无效。");
				const id = raw.id;
				if (typeof id !== "string" || !LAYER_IDS.includes(id) || seen.has(id)) throw new Error("舆图图层设置无效。");
				seen.add(id);
				const opacity = Number.isFinite(raw.opacity) ? Math.max(0, Math.min(1, raw.opacity)) : 1;
				layers.push({
					id,
					on: !!raw.on,
					opacity
				});
			}
		}
		if (!layers.length) layers = normalizeLayers(null);
		atlasDisplay = {
			layers: normalizeLayers(layers),
			density
		};
	}
	const exploration = data.exploration;
	if (data.weatherKey !== void 0 && (typeof data.weatherKey !== "string" || !/^weather[a-z]{8}$/.test(data.weatherKey))) throw new Error("存档中的降水编号无效。");
	if (exploration) {
		if (!Array.isArray(exploration.regions) || exploration.regions.length > 32768) throw new Error("探索记录无效。");
		const keys = /* @__PURE__ */ new Set();
		for (const r of exploration.regions) {
			if (!Number.isInteger(r.x) || !Number.isInteger(r.z) || Math.abs(r.x) > 1e6 || Math.abs(r.z) > 1e6 || !Array.isArray(r.bits) || r.bits.length !== 128 || r.bits.some((v) => !Number.isInteger(v) || v < 0 || v > 255) || keys.has(`${r.x},${r.z}`)) throw new Error("探索区域无效。");
			keys.add(`${r.x},${r.z}`);
		}
	}
	if (!Number.isInteger(data.seed) || data.seed < 0 || data.seed > 4294967295) throw new Error("存档种子无效。");
	if (data.calendarType !== void 0 && data.calendarType !== "real" && data.calendarType !== "yuan") throw new Error("存档中的历法无效。");
	const climateWeights = normalizeClimateWeights(data.climateWeights);
	if (!data.generation) throw new Error("存档缺少地形生成规则。");
	const generation = normalizeGeneration(data.generation);
	const artificialState = parseArtificialState(data.artificialState);
	if (data.ren !== void 0 && data.ren !== "人") throw new Error("玩家身份无效。");
	const owned = artificialState?.territories.find((t) => t.id === artificialState.playerFactionId);
	const playerState = parsePlayerState(data.playerState ?? {
		name: renName(data.ren_ming),
		factions: owned ? [{
			id: owned.id,
			relationship: "owned",
			mainColor: owned.mainColor,
			trimColor: owned.trimColor
		}] : [],
		...owned ? { activeFactionId: owned.id } : {}
	});
	const playMode = parsePlayMode(data.playMode);
	const creationTimeSpeed = parseCreationTimeSpeed(data.creationTimeSpeed);
	const mystery = playMode === "survival" ? {
		timeSpeed: creationTimeSpeed,
		menuAutoPause: false
	} : parseMysterySettings(data.mystery);
	const playerFaction = data.playerFaction === void 0 ? void 0 : playerFactionOptions(data.playerFaction);
	const profile = playerProfile(data.profile ?? {
		name: playerState.name,
		mainColor: playerFaction?.mainColor ?? owned?.mainColor,
		trimColor: playerFaction?.trimColor ?? owned?.trimColor
	}, playMode);
	playerState.name = profile.name;
	if (artificialState && !generation.artificial?.enabled) throw new Error("无人世界不能包含人类活动信息。");
	if (playerState.factions.some((f) => !artificialState?.territories.some((t) => t.id === f.id))) throw new Error("玩家阵营在世界中不存在。");
	const p = data.player;
	if (data.unixMs !== void 0 && (typeof data.unixMs !== "number" || !Number.isFinite(data.unixMs) || Math.abs(data.unixMs) > 864e13)) throw new Error("存档中的日期无效。");
	if (data.utcOffsetMinutes !== void 0 && (!Number.isInteger(data.utcOffsetMinutes) || Math.abs(data.utcOffsetMinutes) > 840)) throw new Error("存档中的时区无效。");
	if (artificialState) {
		const offset = (data.utcOffsetMinutes ?? 480) * 6e4;
		if (typeof data.unixMs !== "number" || artificialState.epochUnixMs > data.unixMs || artificialState.lastDay < Math.floor((artificialState.epochUnixMs + offset) / 864e5) || artificialState.lastDay > Math.floor((data.unixMs + offset) / 864e5)) throw new Error("存档中的领地时间无效。");
		if (generation.mode === "planet") {
			const size = generation.planet.equatorChunks;
			if (artificialState.claims.some((c) => c.cx < -size / 2 || c.cx >= size / 2 || c.cz < -size / 4 || c.cz >= size / 4)) throw new Error("存档中的领地超出星球范围。");
		}
	}
	if (data.worldName !== void 0 && (typeof data.worldName !== "string" || data.worldName.length > 80)) throw new Error("存档名称无效。");
	if (data.flying !== void 0 && typeof data.flying !== "boolean") throw new Error("存档中的浮空状态无效。");
	if (!p || ![
		"x",
		"y",
		"z",
		"yaw",
		"pitch"
	].every((k) => typeof p[k] === "number" && Number.isFinite(p[k])) || Math.abs(p.x) > 1e7 || Math.abs(p.z) > 1e7 || p.y < -4096 || p.y > 20480 || Math.abs(p.pitch) > Math.PI / 2) throw new Error("存档中的玩家位置无效。");
	if (generation.mode === "planet" && Math.abs(p.z) > generation.planet.equatorChunks * 64 / 4) throw new Error("存档位置超出星球南北极范围。");
	return {
		...data.worldKey ? { worldKey: data.worldKey } : {},
		...exploration ? { exploration } : {},
		playMode,
		creationTimeSpeed,
		...atlasDisplay ? { atlasDisplay } : {},
		ren: "人",
		ren_ming: profile.name,
		profile,
		playerState,
		mystery,
		...playerFaction ? { playerFaction } : {},
		ruleVersion: CURRENT_RULE_ID,
		seed: data.seed,
		climateWeights,
		generation,
		...artificialState ? { artificialState } : {},
		calendarType: data.calendarType === "yuan" ? "yuan" : "real",
		unixMs: typeof data.unixMs === "number" ? data.unixMs : void 0,
		player: {
			x: p.x,
			y: p.y,
			z: p.z,
			yaw: p.yaw,
			pitch: p.pitch
		},
		...data.utcOffsetMinutes !== void 0 ? { utcOffsetMinutes: data.utcOffsetMinutes } : {},
		...typeof data.weatherKey === "string" ? { weatherKey: data.weatherKey } : {},
		...data.worldName !== void 0 ? { worldName: data.worldName } : {},
		...playMode === "survival" ? { flying: false } : data.flying !== void 0 ? { flying: data.flying } : {}
	};
}
// node_modules/fflate/esm/index.mjs
var require = createRequire("/");
var _a;
try {
	_a = require("worker_threads"), _a.Worker, _a.isMarkedAsUntransferable;
} catch (e) {}
var u8 = Uint8Array;
var u16 = Uint16Array;
var i32 = Int32Array;
var fleb = new u8([
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	1,
	1,
	1,
	1,
	2,
	2,
	2,
	2,
	3,
	3,
	3,
	3,
	4,
	4,
	4,
	4,
	5,
	5,
	5,
	5,
	0,
	0,
	0,
	0
]);
var fdeb = new u8([
	0,
	0,
	0,
	0,
	1,
	1,
	2,
	2,
	3,
	3,
	4,
	4,
	5,
	5,
	6,
	6,
	7,
	7,
	8,
	8,
	9,
	9,
	10,
	10,
	11,
	11,
	12,
	12,
	13,
	13,
	0,
	0
]);
var clim = new u8([
	16,
	17,
	18,
	0,
	8,
	7,
	9,
	6,
	10,
	5,
	11,
	4,
	12,
	3,
	13,
	2,
	14,
	1,
	15
]);
var freb = function(eb, start) {
	var b = new u16(31);
	for (var i = 0; i < 31; ++i) b[i] = start += 1 << eb[i - 1];
	var r = new i32(b[30]);
	for (var i = 1; i < 30; ++i) for (var j = b[i]; j < b[i + 1]; ++j) r[j] = j - b[i] << 5 | i;
	return {
		b,
		r
	};
};
var _a = freb(fleb, 2);
var fl = _a.b;
var revfl = _a.r;
fl[28] = 258, revfl[258] = 28;
var _b = freb(fdeb, 0);
var fd = _b.b;
var revfd = _b.r;
var rev = new u16(32768);
for (var i = 0; i < 32768; ++i) {
	var x = (i & 43690) >> 1 | (i & 21845) << 1;
	x = (x & 52428) >> 2 | (x & 13107) << 2;
	x = (x & 61680) >> 4 | (x & 3855) << 4;
	rev[i] = ((x & 65280) >> 8 | (x & 255) << 8) >> 1;
}
var hMap = (function(cd, mb, r) {
	var s = cd.length;
	var i = 0;
	var l = new u16(mb);
	for (; i < s; ++i) if (cd[i]) ++l[cd[i] - 1];
	var le = new u16(mb);
	for (i = 1; i < mb; ++i) le[i] = le[i - 1] + l[i - 1] << 1;
	var co;
	if (r) {
		co = new u16(1 << mb);
		var rvb = 15 - mb;
		for (i = 0; i < s; ++i) if (cd[i]) {
			var sv = i << 4 | cd[i];
			var r_1 = mb - cd[i];
			var v = le[cd[i] - 1]++ << r_1;
			for (var m = v | (1 << r_1) - 1; v <= m; ++v) co[rev[v] >> rvb] = sv;
		}
	} else {
		co = new u16(s);
		for (i = 0; i < s; ++i) if (cd[i]) co[i] = rev[le[cd[i] - 1]++] >> 15 - cd[i];
	}
	return co;
});
var flt = new u8(288);
for (var i = 0; i < 144; ++i) flt[i] = 8;
for (var i = 144; i < 256; ++i) flt[i] = 9;
for (var i = 256; i < 280; ++i) flt[i] = 7;
for (var i = 280; i < 288; ++i) flt[i] = 8;
var fdt = new u8(32);
for (var i = 0; i < 32; ++i) fdt[i] = 5;
var flm = /*#__PURE__*/ hMap(flt, 9, 0);
var flrm = /*#__PURE__*/ hMap(flt, 9, 1);
var fdm = /*#__PURE__*/ hMap(fdt, 5, 0);
var fdrm = /*#__PURE__*/ hMap(fdt, 5, 1);
var max = function(a) {
	var m = a[0];
	for (var i = 1; i < a.length; ++i) if (a[i] > m) m = a[i];
	return m;
};
var bits = function(d, p, m) {
	var o = p / 8 | 0;
	return (d[o] | d[o + 1] << 8) >> (p & 7) & m;
};
var bits16 = function(d, p) {
	var o = p / 8 | 0;
	return (d[o] | d[o + 1] << 8 | d[o + 2] << 16) >> (p & 7);
};
var shft = function(p) {
	return (p + 7) / 8 | 0;
};
var slc = function(v, s, e) {
	if (s == null || s < 0) s = 0;
	if (e == null || e > v.length) e = v.length;
	return new u8(v.subarray(s, e));
};
var ec = [
	"unexpected EOF",
	"invalid block type",
	"invalid length/literal",
	"invalid distance",
	"stream finished",
	"no stream handler",
	,
	"no callback",
	"invalid UTF-8 data",
	"extra field too long",
	"date not in range 1980-2099",
	"filename too long",
	"stream finishing",
	"invalid zip data"
];
var err = function(ind, msg, nt) {
	var e = new Error(msg || ec[ind]);
	e.code = ind;
	if (Error.captureStackTrace) Error.captureStackTrace(e, err);
	if (!nt) throw e;
	return e;
};
var inflt = function(dat, st, buf, dict) {
	var sl = dat.length, dl = dict ? dict.length : 0;
	if (!sl || st.f && !st.l) return buf || new u8(0);
	var noBuf = !buf;
	var resize = noBuf || st.i != 2;
	var noSt = st.i;
	if (noBuf) buf = new u8(sl * 3);
	var cbuf = function(l) {
		var bl = buf.length;
		if (l > bl) {
			var nbuf = new u8(Math.max(bl * 2, l));
			nbuf.set(buf);
			buf = nbuf;
		}
	};
	var final = st.f || 0, pos = st.p || 0, bt = st.b || 0, lm = st.l, dm = st.d, lbt = st.m, dbt = st.n;
	var tbts = sl * 8;
	do {
		if (!lm) {
			final = bits(dat, pos, 1);
			var type = bits(dat, pos + 1, 3);
			pos += 3;
			if (!type) {
				var s = shft(pos) + 4, l = dat[s - 4] | dat[s - 3] << 8, t = s + l;
				if (t > sl) {
					if (noSt) err(0);
					break;
				}
				if (resize) cbuf(bt + l);
				buf.set(dat.subarray(s, t), bt);
				st.b = bt += l, st.p = pos = t * 8, st.f = final;
				continue;
			} else if (type == 1) lm = flrm, dm = fdrm, lbt = 9, dbt = 5;
			else if (type == 2) {
				var hLit = bits(dat, pos, 31) + 257, hcLen = bits(dat, pos + 10, 15) + 4;
				var tl = hLit + bits(dat, pos + 5, 31) + 1;
				pos += 14;
				var ldt = new u8(tl);
				var clt = new u8(19);
				for (var i = 0; i < hcLen; ++i) clt[clim[i]] = bits(dat, pos + i * 3, 7);
				pos += hcLen * 3;
				var clb = max(clt), clbmsk = (1 << clb) - 1;
				var clm = hMap(clt, clb, 1);
				for (var i = 0; i < tl;) {
					var r = clm[bits(dat, pos, clbmsk)];
					pos += r & 15;
					var s = r >> 4;
					if (s < 16) ldt[i++] = s;
					else {
						var c = 0, n = 0;
						if (s == 16) n = 3 + bits(dat, pos, 3), pos += 2, c = ldt[i - 1];
						else if (s == 17) n = 3 + bits(dat, pos, 7), pos += 3;
						else if (s == 18) n = 11 + bits(dat, pos, 127), pos += 7;
						while (n--) ldt[i++] = c;
					}
				}
				var lt = ldt.subarray(0, hLit), dt = ldt.subarray(hLit);
				lbt = max(lt);
				dbt = max(dt);
				lm = hMap(lt, lbt, 1);
				dm = hMap(dt, dbt, 1);
			} else err(1);
			if (pos > tbts) {
				if (noSt) err(0);
				break;
			}
		}
		if (resize) cbuf(bt + 131072);
		var lms = (1 << lbt) - 1, dms = (1 << dbt) - 1;
		var lpos = pos;
		for (;; lpos = pos) {
			var c = lm[bits16(dat, pos) & lms], sym = c >> 4;
			pos += c & 15;
			if (pos > tbts) {
				if (noSt) err(0);
				break;
			}
			if (!c) err(2);
			if (sym < 256) buf[bt++] = sym;
			else if (sym == 256) {
				lpos = pos, lm = null;
				break;
			} else {
				var add = sym - 254;
				if (sym > 264) {
					var i = sym - 257, b = fleb[i];
					add = bits(dat, pos, (1 << b) - 1) + fl[i];
					pos += b;
				}
				var d = dm[bits16(dat, pos) & dms], dsym = d >> 4;
				if (!d) err(3);
				pos += d & 15;
				var dt = fd[dsym];
				if (dsym > 3) {
					var b = fdeb[dsym];
					dt += bits16(dat, pos) & (1 << b) - 1, pos += b;
				}
				if (pos > tbts) {
					if (noSt) err(0);
					break;
				}
				if (resize) cbuf(bt + 131072);
				var end = bt + add;
				if (bt < dt) {
					var shift = dl - dt, dend = Math.min(dt, end);
					if (shift + bt < 0) err(3);
					for (; bt < dend; ++bt) buf[bt] = dict[shift + bt];
				}
				for (; bt < end; ++bt) buf[bt] = buf[bt - dt];
			}
		}
		st.l = lm, st.p = lpos, st.b = bt, st.f = final;
		if (lm) final = 1, st.m = lbt, st.d = dm, st.n = dbt;
	} while (!final);
	return bt != buf.length && noBuf ? slc(buf, 0, bt) : buf.subarray(0, bt);
};
var wbits = function(d, p, v) {
	v <<= p & 7;
	var o = p / 8 | 0;
	d[o] |= v;
	d[o + 1] |= v >> 8;
};
var wbits16 = function(d, p, v) {
	v <<= p & 7;
	var o = p / 8 | 0;
	d[o] |= v;
	d[o + 1] |= v >> 8;
	d[o + 2] |= v >> 16;
};
var hTree = function(d, mb) {
	var t = [];
	for (var i = 0; i < d.length; ++i) if (d[i]) t.push({
		s: i,
		f: d[i]
	});
	var s = t.length;
	var t2 = t.slice();
	if (!s) return {
		t: et,
		l: 0
	};
	if (s == 1) {
		var v = new u8(t[0].s + 1);
		v[t[0].s] = 1;
		return {
			t: v,
			l: 1
		};
	}
	t.sort(function(a, b) {
		return a.f - b.f;
	});
	t.push({
		s: -1,
		f: 25001
	});
	var l = t[0], r = t[1], i0 = 0, i1 = 1, i2 = 2;
	t[0] = {
		s: -1,
		f: l.f + r.f,
		l,
		r
	};
	while (i1 != s - 1) {
		l = t[t[i0].f < t[i2].f ? i0++ : i2++];
		r = t[i0 != i1 && t[i0].f < t[i2].f ? i0++ : i2++];
		t[i1++] = {
			s: -1,
			f: l.f + r.f,
			l,
			r
		};
	}
	var maxSym = t2[0].s;
	for (var i = 1; i < s; ++i) if (t2[i].s > maxSym) maxSym = t2[i].s;
	var tr = new u16(maxSym + 1);
	var mbt = ln(t[i1 - 1], tr, 0);
	if (mbt > mb) {
		var i = 0, dt = 0;
		var lft = mbt - mb, cst = 1 << lft;
		t2.sort(function(a, b) {
			return tr[b.s] - tr[a.s] || a.f - b.f;
		});
		for (; i < s; ++i) {
			var i2_1 = t2[i].s;
			if (tr[i2_1] > mb) {
				dt += cst - (1 << mbt - tr[i2_1]);
				tr[i2_1] = mb;
			} else break;
		}
		dt >>= lft;
		while (dt > 0) {
			var i2_2 = t2[i].s;
			if (tr[i2_2] < mb) dt -= 1 << mb - tr[i2_2]++ - 1;
			else ++i;
		}
		for (; i >= 0 && dt; --i) {
			var i2_3 = t2[i].s;
			if (tr[i2_3] == mb) {
				--tr[i2_3];
				++dt;
			}
		}
		mbt = mb;
	}
	return {
		t: new u8(tr),
		l: mbt
	};
};
var ln = function(n, l, d) {
	return n.s == -1 ? Math.max(ln(n.l, l, d + 1), ln(n.r, l, d + 1)) : l[n.s] = d;
};
var lc = function(c) {
	var s = c.length;
	while (s && !c[--s]);
	var cl = new u16(++s);
	var cli = 0, cln = c[0], cls = 1;
	var w = function(v) {
		cl[cli++] = v;
	};
	for (var i = 1; i <= s; ++i) if (c[i] == cln && i != s) ++cls;
	else {
		if (!cln && cls > 2) {
			for (; cls > 138; cls -= 138) w(32754);
			if (cls > 2) {
				w(cls > 10 ? cls - 11 << 5 | 28690 : cls - 3 << 5 | 12305);
				cls = 0;
			}
		} else if (cls > 3) {
			w(cln), --cls;
			for (; cls > 6; cls -= 6) w(8304);
			if (cls > 2) w(cls - 3 << 5 | 8208), cls = 0;
		}
		while (cls--) w(cln);
		cls = 1;
		cln = c[i];
	}
	return {
		c: cl.subarray(0, cli),
		n: s
	};
};
var clen = function(cf, cl) {
	var l = 0;
	for (var i = 0; i < cl.length; ++i) l += cf[i] * cl[i];
	return l;
};
var wfblk = function(out, pos, dat) {
	var s = dat.length;
	var o = shft(pos + 2);
	out[o] = s & 255;
	out[o + 1] = s >> 8;
	out[o + 2] = out[o] ^ 255;
	out[o + 3] = out[o + 1] ^ 255;
	for (var i = 0; i < s; ++i) out[o + i + 4] = dat[i];
	return (o + 4 + s) * 8;
};
var wblk = function(dat, out, final, syms, lf, df, eb, li, bs, bl, p) {
	wbits(out, p++, final);
	++lf[256];
	var _a = hTree(lf, 15), dlt = _a.t, mlb = _a.l;
	var _b = hTree(df, 15), ddt = _b.t, mdb = _b.l;
	var _c = lc(dlt), lclt = _c.c, nlc = _c.n;
	var _d = lc(ddt), lcdt = _d.c, ndc = _d.n;
	var lcfreq = new u16(19);
	for (var i = 0; i < lclt.length; ++i) ++lcfreq[lclt[i] & 31];
	for (var i = 0; i < lcdt.length; ++i) ++lcfreq[lcdt[i] & 31];
	var _e = hTree(lcfreq, 7), lct = _e.t, mlcb = _e.l;
	var nlcc = 19;
	for (; nlcc > 4 && !lct[clim[nlcc - 1]]; --nlcc);
	var flen = bl + 5 << 3;
	var ftlen = clen(lf, flt) + clen(df, fdt) + eb;
	var dtlen = clen(lf, dlt) + clen(df, ddt) + eb + 14 + 3 * nlcc + clen(lcfreq, lct) + 2 * lcfreq[16] + 3 * lcfreq[17] + 7 * lcfreq[18];
	if (bs >= 0 && flen <= ftlen && flen <= dtlen) return wfblk(out, p, dat.subarray(bs, bs + bl));
	var lm, ll, dm, dl;
	wbits(out, p, 1 + (dtlen < ftlen)), p += 2;
	if (dtlen < ftlen) {
		lm = hMap(dlt, mlb, 0), ll = dlt, dm = hMap(ddt, mdb, 0), dl = ddt;
		var llm = hMap(lct, mlcb, 0);
		wbits(out, p, nlc - 257);
		wbits(out, p + 5, ndc - 1);
		wbits(out, p + 10, nlcc - 4);
		p += 14;
		for (var i = 0; i < nlcc; ++i) wbits(out, p + 3 * i, lct[clim[i]]);
		p += 3 * nlcc;
		var lcts = [lclt, lcdt];
		for (var it = 0; it < 2; ++it) {
			var clct = lcts[it];
			for (var i = 0; i < clct.length; ++i) {
				var len = clct[i] & 31;
				wbits(out, p, llm[len]), p += lct[len];
				if (len > 15) wbits(out, p, clct[i] >> 5 & 127), p += clct[i] >> 12;
			}
		}
	} else lm = flm, ll = flt, dm = fdm, dl = fdt;
	for (var i = 0; i < li; ++i) {
		var sym = syms[i];
		if (sym > 255) {
			var len = sym >> 18 & 31;
			wbits16(out, p, lm[len + 257]), p += ll[len + 257];
			if (len > 7) wbits(out, p, sym >> 23 & 31), p += fleb[len];
			var dst = sym & 31;
			wbits16(out, p, dm[dst]), p += dl[dst];
			if (dst > 3) wbits16(out, p, sym >> 5 & 8191), p += fdeb[dst];
		} else wbits16(out, p, lm[sym]), p += ll[sym];
	}
	wbits16(out, p, lm[256]);
	return p + ll[256];
};
var deo = /*#__PURE__*/ new i32([
	65540,
	131080,
	131088,
	131104,
	262176,
	1048704,
	1048832,
	2114560,
	2117632
]);
var et = /*#__PURE__*/ new u8(0);
var dflt = function(dat, lvl, plvl, pre, post, st) {
	var s = st.z || dat.length;
	var o = new u8(pre + s + 5 * (1 + Math.ceil(s / 7e3)) + post);
	var w = o.subarray(pre, o.length - post);
	var lst = st.l;
	var pos = (st.r || 0) & 7;
	if (lvl) {
		if (pos) w[0] = st.r >> 3;
		var opt = deo[lvl - 1];
		var n = opt >> 13, c = opt & 8191;
		var msk_1 = (1 << plvl) - 1;
		var prev = st.p || new u16(32768), head = st.h || new u16(msk_1 + 1);
		var bs1_1 = Math.ceil(plvl / 3), bs2_1 = 2 * bs1_1;
		var hsh = function(i) {
			return (dat[i] ^ dat[i + 1] << bs1_1 ^ dat[i + 2] << bs2_1) & msk_1;
		};
		var syms = new i32(25e3);
		var lf = new u16(288), df = new u16(32);
		var lc_1 = 0, eb = 0, i = st.i || 0, li = 0, wi = st.w || 0, bs = 0;
		for (; i + 2 < s; ++i) {
			var hv = hsh(i);
			var imod = i & 32767, pimod = head[hv];
			prev[imod] = pimod;
			head[hv] = imod;
			if (wi <= i) {
				var rem = s - i;
				if ((lc_1 > 7e3 || li > 24576) && (rem > 423 || !lst)) {
					pos = wblk(dat, w, 0, syms, lf, df, eb, li, bs, i - bs, pos);
					li = lc_1 = eb = 0, bs = i;
					for (var j = 0; j < 286; ++j) lf[j] = 0;
					for (var j = 0; j < 30; ++j) df[j] = 0;
				}
				var l = 2, d = 0, ch_1 = c, dif = imod - pimod & 32767;
				if (rem > 2 && hv == hsh(i - dif)) {
					var maxn = Math.min(n, rem) - 1;
					var maxd = Math.min(32767, i);
					var ml = Math.min(258, rem);
					while (dif <= maxd && --ch_1 && imod != pimod) {
						if (dat[i + l] == dat[i + l - dif]) {
							var nl = 0;
							for (; nl < ml && dat[i + nl] == dat[i + nl - dif]; ++nl);
							if (nl > l) {
								l = nl, d = dif;
								if (nl > maxn) break;
								var mmd = Math.min(dif, nl - 2);
								var md = 0;
								for (var j = 0; j < mmd; ++j) {
									var ti = i - dif + j & 32767;
									var cd = ti - prev[ti] & 32767;
									if (cd > md) md = cd, pimod = ti;
								}
							}
						}
						imod = pimod, pimod = prev[imod];
						dif += imod - pimod & 32767;
					}
				}
				if (d) {
					syms[li++] = 268435456 | revfl[l] << 18 | revfd[d];
					var lin = revfl[l] & 31, din = revfd[d] & 31;
					eb += fleb[lin] + fdeb[din];
					++lf[257 + lin];
					++df[din];
					wi = i + l;
					++lc_1;
				} else {
					syms[li++] = dat[i];
					++lf[dat[i]];
				}
			}
		}
		for (i = Math.max(i, wi); i < s; ++i) {
			syms[li++] = dat[i];
			++lf[dat[i]];
		}
		pos = wblk(dat, w, lst, syms, lf, df, eb, li, bs, i - bs, pos);
		if (!lst) {
			st.r = pos & 7 | w[pos / 8 | 0] << 3;
			pos -= 7;
			st.h = head, st.p = prev, st.i = i, st.w = wi;
		}
	} else {
		for (var i = st.w || 0; i < s + lst; i += 65535) {
			var e = i + 65535;
			if (e >= s) {
				w[pos / 8 | 0] = lst;
				e = s;
			}
			pos = wfblk(w, pos + 1, dat.subarray(i, e));
		}
		st.i = s;
	}
	return slc(o, 0, pre + shft(pos) + post);
};
var crct = /*#__PURE__*/ (function() {
	var t = /* @__PURE__ */ new Int32Array(256);
	for (var i = 0; i < 256; ++i) {
		var c = i, k = 9;
		while (--k) c = (c & 1 && -306674912) ^ c >>> 1;
		t[i] = c;
	}
	return t;
})();
var crc = function() {
	var c = -1;
	return {
		p: function(d) {
			var cr = c;
			for (var i = 0; i < d.length; ++i) cr = crct[cr & 255 ^ d[i]] ^ cr >>> 8;
			c = cr;
		},
		d: function() {
			return ~c;
		}
	};
};
var dopt = function(dat, opt, pre, post, st) {
	if (!st) {
		st = { l: 1 };
		if (opt.dictionary) {
			var dict = opt.dictionary.subarray(-32768);
			var newDat = new u8(dict.length + dat.length);
			newDat.set(dict);
			newDat.set(dat, dict.length);
			dat = newDat;
			st.w = dict.length;
		}
	}
	return dflt(dat, opt.level == null ? 6 : opt.level, opt.mem == null ? st.l ? Math.ceil(Math.max(8, Math.min(13, Math.log(dat.length))) * 1.5) : 20 : 12 + opt.mem, pre, post, st);
};
var mrg = function(a, b) {
	var o = {};
	for (var k in a) o[k] = a[k];
	for (var k in b) o[k] = b[k];
	return o;
};
var b2 = function(d, b) {
	return d[b] | d[b + 1] << 8;
};
var b4 = function(d, b) {
	return (d[b] | d[b + 1] << 8 | d[b + 2] << 16 | d[b + 3] << 24) >>> 0;
};
var b8 = function(d, b) {
	return b4(d, b) + b4(d, b + 4) * 4294967296;
};
var wbytes = function(d, b, v) {
	for (; v; ++b) d[b] = v, v >>>= 8;
};
var gzs = function(d) {
	if (d[0] != 31 || d[1] != 139 || d[2] != 8) err(6, "invalid gzip data");
	var flg = d[3];
	var st = 10;
	if (flg & 4) st += (d[10] | d[11] << 8) + 2;
	for (var zs = (flg >> 3 & 1) + (flg >> 4 & 1); zs > 0; zs -= !d[st++]);
	return st + (flg & 2);
};
var gzl = function(d) {
	var l = d.length;
	return (d[l - 4] | d[l - 3] << 8 | d[l - 2] << 16 | d[l - 1] << 24) >>> 0;
};
/**
* Compresses data with DEFLATE without any wrapper
* @param data The data to compress
* @param opts The compression options
* @returns The deflated version of the data
*/
function deflateSync(data, opts) {
	return dopt(data, opts || {}, 0, 0);
}
function inflateSync(data, opts) {
	return inflt(data, { i: 2 }, opts && opts.out, opts && opts.dictionary);
}
function gunzipSync(data, opts) {
	var st = gzs(data);
	if (st + 8 > data.length) err(6, "invalid gzip data");
	return inflt(data.subarray(st, -8), { i: 2 }, opts && opts.out || new u8(gzl(data)), opts && opts.dictionary);
}
var fltn = function(d, p, t, o) {
	for (var k in d) {
		var val = d[k], n = p + k, op = o;
		if (Array.isArray(val)) op = mrg(o, val[1]), val = val[0];
		if (ArrayBuffer.isView(val)) t[n] = [val, op];
		else {
			t[n += "/"] = [new u8(0), op];
			fltn(val, n, t, o);
		}
	}
};
var te = typeof TextEncoder != "undefined" && /*#__PURE__*/ new TextEncoder();
var td = typeof TextDecoder != "undefined" && /*#__PURE__*/ new TextDecoder();
try {
	td.decode(et, { stream: true });
} catch (e) {}
var dutf8 = function(d) {
	for (var r = "", i = 0;;) {
		var c = d[i++];
		var eb = (c > 127) + (c > 223) + (c > 239);
		if (i + eb > d.length) return {
			s: r,
			r: slc(d, i - 1)
		};
		if (!eb) r += String.fromCharCode(c);
		else if (eb == 3) c = ((c & 15) << 18 | (d[i++] & 63) << 12 | (d[i++] & 63) << 6 | d[i++] & 63) - 65536, r += String.fromCharCode(55296 | c >> 10, 56320 | c & 1023);
		else if (eb & 1) r += String.fromCharCode((c & 31) << 6 | d[i++] & 63);
		else r += String.fromCharCode((c & 15) << 12 | (d[i++] & 63) << 6 | d[i++] & 63);
	}
};
/**
* Converts a string into a Uint8Array for use with compression/decompression methods
* @param str The string to encode
* @param latin1 Whether or not to interpret the data as Latin-1. This should
*               not need to be true unless decoding a binary string.
* @returns The string encoded in UTF-8/Latin-1 binary
*/
function strToU8(str, latin1) {
	if (latin1) {
		var ar_1 = new u8(str.length);
		for (var i = 0; i < str.length; ++i) ar_1[i] = str.charCodeAt(i);
		return ar_1;
	}
	if (te) return te.encode(str);
	var l = str.length;
	var ar = new u8(str.length + (str.length >> 1));
	var ai = 0;
	var w = function(v) {
		ar[ai++] = v;
	};
	for (var i = 0; i < l; ++i) {
		if (ai + 5 > ar.length) {
			var n = new u8(ai + 8 + (l - i << 1));
			n.set(ar);
			ar = n;
		}
		var c = str.charCodeAt(i);
		if (c < 128 || latin1) w(c);
		else if (c < 2048) w(192 | c >> 6), w(128 | c & 63);
		else if (c > 55295 && c < 57344) c = 65536 + (c & 1047552) | str.charCodeAt(++i) & 1023, w(240 | c >> 18), w(128 | c >> 12 & 63), w(128 | c >> 6 & 63), w(128 | c & 63);
		else w(224 | c >> 12), w(128 | c >> 6 & 63), w(128 | c & 63);
	}
	return slc(ar, 0, ai);
}
/**
* Converts a Uint8Array to a string
* @param dat The data to decode to string
* @param latin1 Whether or not to interpret the data as Latin-1. This should
*               not need to be true unless encoding to binary string.
* @returns The original UTF-8/Latin-1 string
*/
function strFromU8(dat, latin1) {
	if (latin1) {
		var r = "";
		for (var i = 0; i < dat.length; i += 16384) r += String.fromCharCode.apply(null, dat.subarray(i, i + 16384));
		return r;
	} else if (td) return td.decode(dat);
	else {
		var _a = dutf8(dat), s = _a.s, r = _a.r;
		if (r.length) err(8);
		return s;
	}
}
var slzh = function(d, b) {
	return b + 30 + b2(d, b + 26) + b2(d, b + 28);
};
var zh = function(d, b, z) {
	var fnl = b2(d, b + 28), efl = b2(d, b + 30), fn = strFromU8(d.subarray(b + 46, b + 46 + fnl), !(b2(d, b + 8) & 2048)), es = b + 46 + fnl;
	var _a = z64hs(d, es, efl, z, b4(d, b + 20), b4(d, b + 24), b4(d, b + 42)), sc = _a[0], su = _a[1], off = _a[2];
	return [
		b2(d, b + 10),
		sc,
		su,
		fn,
		es + efl + b2(d, b + 32),
		off
	];
};
var z64hs = function(d, b, l, z, sc, su, off) {
	var nsc = sc == 4294967295, nsu = su == 4294967295, noff = off == 4294967295, e = b + l;
	var nf = nsc + nsu + noff;
	if (z && nf) {
		for (; b + 4 < e; b += 4 + b2(d, b + 2)) if (b2(d, b) == 1) return [
			nsc ? b8(d, b + 4 + 8 * nsu) : sc,
			nsu ? b8(d, b + 4) : su,
			noff ? b8(d, b + 4 + 8 * (nsu + nsc)) : off,
			1
		];
		if (z < 2) err(13);
	}
	return [
		sc,
		su,
		off,
		0
	];
};
var exfl = function(ex) {
	var le = 0;
	if (ex) for (var k in ex) {
		var l = ex[k].length;
		if (l > 65535) err(9);
		le += l + 4;
	}
	return le;
};
var wzh = function(d, b, f, fn, u, c, ce, co) {
	var fl = fn.length, ex = f.extra, col = co && co.length;
	var exl = exfl(ex);
	wbytes(d, b, ce != null ? 33639248 : 67324752), b += 4;
	if (ce != null) d[b++] = 20, d[b++] = f.os;
	d[b] = 20, b += 2;
	d[b++] = f.flag << 1 | (c < 0 && 8), d[b++] = u && 8;
	d[b++] = f.compression & 255, d[b++] = f.compression >> 8;
	var dt = new Date(f.mtime == null ? Date.now() : f.mtime), y = dt.getFullYear() - 1980;
	if (y < 0 || y > 119) err(10);
	wbytes(d, b, y << 25 | dt.getMonth() + 1 << 21 | dt.getDate() << 16 | dt.getHours() << 11 | dt.getMinutes() << 5 | dt.getSeconds() >> 1), b += 4;
	if (c != -1) {
		wbytes(d, b, f.crc);
		wbytes(d, b + 4, c < 0 ? -c - 2 : c);
		wbytes(d, b + 8, f.size);
	}
	wbytes(d, b + 12, fl);
	wbytes(d, b + 14, exl), b += 16;
	if (ce != null) {
		wbytes(d, b, col);
		wbytes(d, b + 6, f.attrs);
		wbytes(d, b + 10, ce), b += 14;
	}
	d.set(fn, b);
	b += fl;
	if (exl) for (var k in ex) {
		var exf = ex[k], l = exf.length;
		wbytes(d, b, +k);
		wbytes(d, b + 2, l);
		d.set(exf, b + 4), b += 4 + l;
	}
	if (col) d.set(co, b), b += col;
	return b;
};
var wzf = function(o, b, c, d, e) {
	wbytes(o, b, 101010256);
	wbytes(o, b + 8, c);
	wbytes(o, b + 10, c);
	wbytes(o, b + 12, d);
	wbytes(o, b + 16, e);
};
/**
* A pass-through stream to keep data uncompressed in a ZIP archive.
*/
var ZipPassThrough = /* @__PURE__ */ function() {
	/**
	* Creates a pass-through stream that can be added to ZIP archives
	* @param filename The filename to associate with this data stream
	*/
	function ZipPassThrough(filename) {
		this.filename = filename;
		this.c = crc();
		this.size = 0;
		this.compression = 0;
	}
	/**
	* Processes a chunk and pushes to the output stream. You can override this
	* method in a subclass for custom behavior, but by default this passes
	* the data through. You must call this.ondata(err, chunk, final) at some
	* point in this method.
	* @param chunk The chunk to process
	* @param final Whether this is the last chunk
	*/
	ZipPassThrough.prototype.process = function(chunk, final) {
		this.ondata(null, chunk, final);
	};
	/**
	* Pushes a chunk to be added. If you are subclassing this with a custom
	* compression algorithm, note that you must push data from the source
	* file only, pre-compression.
	* @param chunk The chunk to push
	* @param final Whether this is the last chunk
	*/
	ZipPassThrough.prototype.push = function(chunk, final) {
		if (!this.ondata) err(5);
		this.c.p(chunk);
		this.size += chunk.length;
		if (final) this.crc = this.c.d();
		this.process(chunk, final || false);
	};
	return ZipPassThrough;
}();
/**
* A zippable archive to which files can incrementally be added
*/
var Zip = /* @__PURE__ */ function() {
	/**
	* Creates an empty ZIP archive to which files can be added
	* @param cb The callback to call whenever data for the generated ZIP archive
	*           is available
	*/
	function Zip(cb) {
		this.ondata = cb;
		this.u = [];
		this.d = 1;
	}
	/**
	* Adds a file to the ZIP archive
	* @param file The file stream to add
	*/
	Zip.prototype.add = function(file) {
		var _this = this;
		if (!this.ondata) err(5);
		if (this.d & 2) this.ondata(err(4 + (this.d & 1) * 8, 0, 1), null, false);
		else {
			var f = strToU8(file.filename), fl_1 = f.length;
			var com = file.comment, o = com && strToU8(com);
			var u = fl_1 != file.filename.length || o && com.length != o.length;
			var hl_1 = fl_1 + exfl(file.extra) + 30;
			if (fl_1 > 65535) this.ondata(err(11, 0, 1), null, false);
			var header = new u8(hl_1);
			wzh(header, 0, file, f, u, -1);
			var chks_1 = [header];
			var pAll_1 = function() {
				for (var _i = 0, chks_2 = chks_1; _i < chks_2.length; _i++) {
					var chk = chks_2[_i];
					_this.ondata(null, chk, false);
				}
				chks_1 = [];
			};
			var tr_1 = this.d;
			this.d = 0;
			var ind_1 = this.u.length;
			var uf_1 = mrg(file, {
				f,
				u,
				o,
				t: function() {
					if (file.terminate) file.terminate();
				},
				r: function() {
					pAll_1();
					if (tr_1) {
						var nxt = _this.u[ind_1 + 1];
						if (nxt) nxt.r();
						else _this.d = 1;
					}
					tr_1 = 1;
				}
			});
			var cl_1 = 0;
			file.ondata = function(err, dat, final) {
				if (err) {
					_this.ondata(err, dat, final);
					_this.terminate();
				} else {
					cl_1 += dat.length;
					chks_1.push(dat);
					if (final) {
						var dd = new u8(16);
						wbytes(dd, 0, 134695760);
						wbytes(dd, 4, file.crc);
						wbytes(dd, 8, cl_1);
						wbytes(dd, 12, file.size);
						chks_1.push(dd);
						uf_1.c = cl_1, uf_1.b = hl_1 + cl_1 + 16, uf_1.crc = file.crc, uf_1.size = file.size;
						if (tr_1) uf_1.r();
						tr_1 = 1;
					} else if (tr_1) pAll_1();
				}
			};
			this.u.push(uf_1);
		}
	};
	/**
	* Ends the process of adding files and prepares to emit the final chunks.
	* This *must* be called after adding all desired files for the resulting
	* ZIP file to work properly.
	*/
	Zip.prototype.end = function() {
		var _this = this;
		if (this.d & 2) {
			this.ondata(err(4 + (this.d & 1) * 8, 0, 1), null, true);
			return;
		}
		if (this.d) this.e();
		else this.u.push({
			r: function() {
				if (!(_this.d & 1)) return;
				_this.u.splice(-1, 1);
				_this.e();
			},
			t: function() {}
		});
		this.d = 3;
	};
	Zip.prototype.e = function() {
		var bt = 0, l = 0, tl = 0;
		for (var _i = 0, _a = this.u; _i < _a.length; _i++) {
			var f = _a[_i];
			tl += 46 + f.f.length + exfl(f.extra) + (f.o ? f.o.length : 0);
		}
		var out = new u8(tl + 22);
		for (var _b = 0, _c = this.u; _b < _c.length; _b++) {
			var f = _c[_b];
			wzh(out, bt, f, f.f, f.u, -f.c - 2, l, f.o);
			bt += 46 + f.f.length + exfl(f.extra) + (f.o ? f.o.length : 0), l += f.b;
		}
		wzf(out, bt, this.u.length, tl, l);
		this.ondata(null, out, true);
		this.d = 2;
	};
	/**
	* A method to terminate any internal workers used by the stream. Subsequent
	* calls to add() will fail.
	*/
	Zip.prototype.terminate = function() {
		for (var _i = 0, _a = this.u; _i < _a.length; _i++) _a[_i].t();
		this.d = 2;
	};
	return Zip;
}();
/**
* Synchronously creates a ZIP file. Prefer using `zip` for better performance
* with more than one file.
* @param data The directory structure for the ZIP archive
* @param opts The main options, merged with per-file options
* @returns The generated ZIP archive
*/
function zipSync(data, opts) {
	if (!opts) opts = {};
	var r = {};
	var files = [];
	fltn(data, "", r, opts);
	var o = 0;
	var tot = 0;
	for (var fn in r) {
		var _a = r[fn], file = _a[0], p = _a[1];
		var compression = p.level == 0 ? 0 : 8;
		var f = strToU8(fn), s = f.length;
		var com = p.comment, m = com && strToU8(com), ms = m && m.length;
		var exl = exfl(p.extra);
		if (s > 65535) err(11);
		var d = compression ? deflateSync(file, p) : file, l = d.length;
		var c = crc();
		c.p(file);
		files.push(mrg(p, {
			size: file.length,
			crc: c.d(),
			c: d,
			f,
			m,
			u: s != fn.length || m && com.length != ms,
			o,
			compression
		}));
		o += 30 + s + exl + l;
		tot += 76 + 2 * (s + exl) + (ms || 0) + l;
	}
	var out = new u8(tot + 22), oe = o, cdl = tot - o;
	for (var i = 0; i < files.length; ++i) {
		var f = files[i];
		wzh(out, f.o, f, f.f, f.u, f.c.length);
		var badd = 30 + f.f.length + exfl(f.extra);
		out.set(f.c, f.o + badd);
		wzh(out, o, f, f.f, f.u, f.c.length, f.o, f.m), o += 16 + badd + (f.m ? f.m.length : 0);
	}
	wzf(out, o, files.length, cdl, oe);
	return out;
}
/**
* Synchronously decompresses a ZIP archive. Prefer using `unzip` for better
* performance with more than one file.
* @param data The raw compressed ZIP file
* @param opts The ZIP extraction options
* @returns The decompressed files
*/
function unzipSync(data, opts) {
	var files = {};
	var e = data.length - 22;
	for (; b4(data, e) != 101010256; --e) if (!e || data.length - e > 65558) err(13);
	var c = b2(data, e + 8);
	if (!c) return {};
	var o = b4(data, e + 16);
	var z = b4(data, e - 20) == 117853008;
	if (z) {
		var ze = b4(data, e - 12);
		z = b4(data, ze) == 101075792;
		if (z) {
			c = b4(data, ze + 32);
			o = b4(data, ze + 48);
		}
	}
	var fltr = opts && opts.filter;
	for (var i = 0; i < c; ++i) {
		var _a = zh(data, o, z), c_2 = _a[0], sc = _a[1], su = _a[2], fn = _a[3], no = _a[4], off = _a[5], b = slzh(data, off);
		o = no;
		if (!fltr || fltr({
			name: fn,
			size: sc,
			originalSize: su,
			compression: c_2
		})) {
			if (!c_2) files[fn] = slc(data, b, b + sc);
			else if (c_2 == 8) files[fn] = inflateSync(data.subarray(b, b + sc), { out: new u8(su) });
			else err(14, "unknown compression type " + c_2);
		}
	}
	return files;
}
// src/systems/world/SaveArchive.ts
var MAX_SAVE_BYTES = 16777216;
var VALID_SAVE_ID = /^[A-Za-z0-9][A-Za-z0-9_-]{0,79}$/;
var PARTS = [
	"world.json",
	"player.json",
	"human-activity.json"
];
function saveFilename(name, id) {
	if (!VALID_SAVE_ID.test(id)) throw new Error("存档编号无效。");
	return `${name.replace(/[<>:"/\\|?*\x00-\x1f\x7f]/g, "_").replace(/[ .]+$/g, "").slice(0, 80) || "未命名世界"}_${id}.sav`;
}
function saveArchiveFiles(item) {
	if (!VALID_SAVE_ID.test(item.id) || !Number.isFinite(item.createdAt) || !Number.isFinite(item.updatedAt)) throw new Error("存档元数据无效。");
	const { ren, ren_ming, playerFaction, playerState, player, flying, artificialState, ...world } = parseWorldSave(JSON.stringify({
		...item.save,
		worldName: item.name
	}));
	if (!!world.generation.artificial?.enabled !== !!artificialState) throw new Error("世界类型与人类活动信息不一致。");
	const files = {
		"world.json": strToU8(JSON.stringify({
			...world,
			_localSave: {
				version: 3,
				id: item.id,
				createdAt: item.createdAt,
				updatedAt: item.updatedAt
			}
		})),
		"player.json": strToU8(JSON.stringify({
			...playerState,
			position: player,
			flying: flying ?? false
		}))
	};
	if (artificialState) {
		const { playerFactionId, ...human } = artificialState;
		files["human-activity.json"] = strToU8(JSON.stringify(human));
	}
	if (Object.values(files).reduce((size, file) => size + file.length, 0) > 16777216) throw new Error("存档内容过大。");
	return files;
}
function encodeSaveArchive(item, worldData = {}) {
	const files = saveArchiveFiles(item);
	for (const [key, bytes] of Object.entries(worldData)) {
		if (!validDataKey(key) || bytes.length > 67108864) throw new Error("存档区块无效");
		files[`world-data/${key}.bin`] = bytes;
	}
	if (Object.values(files).reduce((n, b) => n + b.length, 0) > 402653184) throw new Error("存档数据过大");
	const result = zipSync(files, { level: Object.keys(worldData).length ? 0 : 6 });
	if (result.length > 402653184) throw new Error("存档文件过大。");
	return result;
}
function decodeSaveArchive(bytes) {
	if (bytes.length > 402653184 || bytes[0] !== 80 || bytes[1] !== 75) throw new Error("请选择有效的 .sav 压缩存档。");
	let total = 0;
	let worldTotal = 0;
	const names = /* @__PURE__ */ new Set();
	let files;
	try {
		files = unzipSync(bytes, { filter: (entry) => {
			const match = /^world-data\/(.+)\.bin$/.exec(entry.name);
			const binary = !!match && validDataKey(match[1]);
			if (!PARTS.includes(entry.name) && !binary || names.has(entry.name)) throw new Error("存档包含无效或重复的文件。");
			names.add(entry.name);
			if (binary) {
				worldTotal += entry.originalSize;
				if (entry.originalSize > 67108864 || worldTotal > 402653184) throw new Error("区块存档过大");
			} else total += entry.originalSize;
			if (total > 16777216) throw new Error("解压后的存档过大。");
			return true;
		} });
	} catch (error) {
		throw new Error(`无法解压存档：${error instanceof Error ? error.message : "文件损坏"}`);
	}
	return parseSaveArchiveFiles(files);
}
function parseSaveArchiveFiles(files) {
	const read = (name) => {
		if (!files[name]) throw new Error(`存档缺少 ${name}。`);
		try {
			return JSON.parse(strFromU8(files[name]));
		} catch {
			throw new Error(`存档中的 ${name} 损坏。`);
		}
	};
	const world = read("world.json"), player = read("player.json");
	const metadata = world?._localSave;
	if (!metadata || metadata.version !== 3 || !VALID_SAVE_ID.test(metadata.id) || typeof metadata.id !== "string" || !Number.isFinite(metadata.createdAt) || !Number.isFinite(metadata.updatedAt)) throw new Error("存档封装版本或元数据无效。");
	if (!world.mystery || typeof world.worldName !== "string" || !world.generation || !player || typeof player !== "object" || [
		"player",
		"playerState",
		"artificialState",
		"ren",
		"ren_ming",
		"playerFaction",
		"flying"
	].some((key) => key in world)) throw new Error("存档分区结构无效。");
	const human = files["human-activity.json"] ? read("human-activity.json") : void 0;
	if (typeof world.generation.artificial?.enabled !== "boolean" || world.generation.artificial?.enabled !== (human !== void 0)) throw new Error("世界类型与人类活动信息不一致。");
	if (human && "playerFactionId" in human) throw new Error("人类活动文件不能包含玩家归属。");
	const { position, flying, ...playerState } = player;
	const active = playerState.factions?.find((f) => f.id === playerState.activeFactionId && f.relationship === "owned");
	const save = parseWorldSave(JSON.stringify({
		...world,
		playerState,
		player: position,
		flying,
		...human ? { artificialState: {
			...human,
			...active ? { playerFactionId: active.id } : {}
		} } : {}
	}));
	const worldData = Object.fromEntries(Object.entries(files).filter(([name]) => name.startsWith("world-data/")).map(([name, data]) => [name.slice(11, -4), data]));
	return {
		id: metadata.id,
		name: save.worldName,
		createdAt: metadata.createdAt,
		updatedAt: metadata.updatedAt,
		save,
		...Object.keys(worldData).length ? { worldData } : {}
	};
}
var FileWorldData = class {
	queues = /* @__PURE__ */ new Map();
	writes = 0;
	directory;
	constructor(directory) {
		this.directory = resolve(directory);
	}
	path(world, key) {
		if (!validWorldKey(world) || !validDataKey(key)) throw new Error("世界数据路径无效");
		return join(this.directory, world, `${key}.bin`);
	}
	entryPath(world, key) {
		return this.path(world, key);
	}
	async get(world, key) {
		const path = this.path(world, key);
		try {
			if ((await stat(path)).size > 67108864) throw new Error("世界数据过大");
			return await readFile(path);
		} catch (error) {
			if (error.code === "ENOENT") return null;
			throw error;
		}
	}
	async put(world, key, bytes) {
		const path = this.path(world, key);
		if (bytes.length > 67108864) throw new Error("世界数据过大");
		const slot = `${world}/${key}`;
		const task = (this.queues.get(slot) ?? Promise.resolve()).catch(() => {}).then(async () => {
			await mkdir(join(this.directory, world), { recursive: true });
			const temporary = `${path}.${randomUUID()}.tmp`;
			try {
				const file = await open(temporary, "wx");
				try {
					await file.writeFile(bytes);
					await file.sync();
				} finally {
					await file.close();
				}
				await rename(temporary, path);
			} finally {
				await unlink(temporary).catch(() => {});
			}
			if (++this.writes % 64 === 0) await this.trim(world);
		});
		this.queues.set(slot, task);
		await task.finally(() => {
			if (this.queues.get(slot) === task) this.queues.delete(slot);
		});
	}
	async entries(world) {
		if (!validWorldKey(world)) throw new Error("世界数据编号无效");
		const dir = join(this.directory, world), out = {};
		let names;
		try {
			names = await readdir(dir);
		} catch (error) {
			if (error.code === "ENOENT") return out;
			throw error;
		}
		let size = 0;
		for (const filename of names) {
			const key = filename.replace(/\.bin$/, "");
			if (!filename.endsWith(".bin") || !validDataKey(key)) continue;
			const bytes = await this.get(world, key);
			if (!bytes) continue;
			size += bytes.length;
			if (size > 335544320) throw new Error("世界导出超过预算");
			out[key] = bytes;
		}
		return out;
	}
	async keys(world) {
		if (!validWorldKey(world)) throw new Error("世界数据编号无效");
		try {
			return (await readdir(join(this.directory, world))).filter((n) => n.endsWith(".bin") && validDataKey(n.slice(0, -4))).map((n) => n.slice(0, -4));
		} catch (error) {
			if (error.code === "ENOENT") return [];
			throw error;
		}
	}
	async copyTo(source, target) {
		if (source === target || !validWorldKey(source) || !validWorldKey(target)) throw new Error("副本世界编号无效");
		await mkdir(join(this.directory, target), { recursive: true });
		let total = 0;
		for (const key of await this.keys(source)) {
			const path = this.path(source, key), info = await lstat(path);
			total += info.size;
			if (!info.isFile() || info.isSymbolicLink() || info.size > 67108864 || total > 335544320) throw new Error("世界数据不可复制");
			await copyFile(path, this.path(target, key), constants.COPYFILE_EXCL);
		}
	}
	async trim(world) {
		const dir = join(this.directory, world), entries = [];
		let total = 0;
		for (const name of await readdir(dir)) {
			if (!name.endsWith(".bin")) continue;
			const info = await stat(join(dir, name));
			total += info.size;
			if (/^(chunk|preview)_/.test(name)) entries.push({
				name,
				size: info.size,
				time: info.mtimeMs
			});
		}
		for (const entry of entries.sort((a, b) => a.time - b.time)) {
			if (total <= 268435456) break;
			await unlink(join(dir, entry.name));
			total -= entry.size;
		}
	}
};
// src/systems/world/WorldDataCodec.ts
var MAX_ENTRY = 67108864;
var arrays = {
	Uint8Array,
	Uint8ClampedArray,
	Uint16Array,
	Uint32Array,
	Int16Array,
	Int32Array,
	Float32Array,
	Float64Array
};
var crcTable = Uint32Array.from({ length: 256 }, (_, i) => {
	let n = i;
	for (let bit = 0; bit < 8; bit++) n = n & 1 ? 3988292384 ^ n >>> 1 : n >>> 1;
	return n >>> 0;
});
function checksum(bytes) {
	let crc = -1;
	for (const byte of bytes) crc = crcTable[(crc ^ byte) & 255] ^ crc >>> 8;
	return (crc ^ -1) >>> 0;
}
function decodeWorldData(bytes) {
	if (bytes.length < 18 || bytes.length > MAX_ENTRY || bytes[0] !== 31 || bytes[1] !== 139) throw new Error("区块缓存无效");
	const expected = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(bytes.length - 4, true);
	if (expected < 4 || expected > MAX_ENTRY) throw new Error("区块解压大小无效");
	const raw = gunzipSync(bytes);
	if (raw.length !== expected) throw new Error("区块缓存大小不符");
	if (checksum(raw) !== new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint32(bytes.length - 8, true)) throw new Error("区块校验失败");
	const headerSize = new DataView(raw.buffer, raw.byteOffset, raw.byteLength).getUint32(0, true);
	if (headerSize > raw.length - 4) throw new Error("区块索引无效");
	let at = 4 + headerSize, next = 0;
	const restore = (v) => {
		if (Array.isArray(v)) return v.map(restore);
		if (v && typeof v === "object") {
			const record = v;
			if ("$array" in record) {
				const Constructor = arrays[record.$array];
				const size = record.bytes;
				if (!Constructor || record.index !== next++ || !Number.isInteger(size) || size < 0 || size % Constructor.BYTES_PER_ELEMENT || at + size > raw.length) throw new Error("区块数组无效");
				const buffer = raw.slice(at, at + size).buffer;
				at += size;
				return new Constructor(buffer);
			}
			return Object.fromEntries(Object.entries(record).map(([k, x]) => [k, restore(x)]));
		}
		return v;
	};
	const value = restore(JSON.parse(new TextDecoder().decode(raw.subarray(4, 4 + headerSize))));
	if (at !== raw.length) throw new Error("区块缓存尾部无效");
	return value;
}
// platforms/saves/archive.ts
async function readSaveMetadata(path) {
	const stat = await lstat(path);
	if (!stat.isFile() || stat.isSymbolicLink() || stat.size > 402653184 || stat.size < 22) throw new Error("不可读的存档文件");
	const file = await open(path, "r");
	const read = async (offset, length) => {
		if (offset < 0 || length < 0 || offset + length > stat.size) throw new Error("存档索引无效");
		const bytes = Buffer.alloc(length);
		if ((await file.read(bytes, 0, length, offset)).bytesRead !== length) throw new Error("存档读取不完整");
		return bytes;
	};
	try {
		const tail = await read(Math.max(0, stat.size - 65557), Math.min(65557, stat.size));
		let end = -1;
		for (let i = tail.length - 22; i >= 0; i--) if (tail.readUInt32LE(i) === 101010256 && i + 22 + tail.readUInt16LE(i + 20) === tail.length) {
			end = i;
			break;
		}
		if (end < 0 || tail.readUInt16LE(end + 4) || tail.readUInt16LE(end + 6) || tail.readUInt16LE(end + 8) !== tail.readUInt16LE(end + 10)) throw new Error("存档目录无效");
		const count = tail.readUInt16LE(end + 10), size = tail.readUInt32LE(end + 12), offset = tail.readUInt32LE(end + 16);
		if (size > 4194304 || offset + size > stat.size - tail.length + end) throw new Error("存档目录过大");
		const directory = await read(offset, size), files = {}, names = /* @__PURE__ */ new Set();
		let at = 0, total = 0, worldTotal = 0;
		for (let i = 0; i < count; i++) {
			if (at + 46 > directory.length || directory.readUInt32LE(at) !== 33639248) throw new Error("存档条目无效");
			const flags = directory.readUInt16LE(at + 8), method = directory.readUInt16LE(at + 10), compressed = directory.readUInt32LE(at + 20), original = directory.readUInt32LE(at + 24);
			const nameSize = directory.readUInt16LE(at + 28), extra = directory.readUInt16LE(at + 30), comment = directory.readUInt16LE(at + 32), local = directory.readUInt32LE(at + 42);
			if (at + 46 + nameSize + extra + comment > directory.length || flags & 1 || ![0, 8].includes(method) || local >= offset) throw new Error("存档条目无效");
			const name = directory.toString("utf8", at + 46, at + 46 + nameSize), binary = /^world-data\/(.+)\.bin$/.exec(name);
			if (names.has(name) || ![
				"world.json",
				"player.json",
				"human-activity.json"
			].includes(name) && !(binary && validDataKey(binary[1]))) throw new Error("存档文件名无效");
			names.add(name);
			if (binary) {
				worldTotal += original;
				if (original > 67108864 || worldTotal > 402653184) throw new Error("区块存档过大");
			} else {
				total += original;
				if (total > 16777216 || compressed > 16777216) throw new Error("存档元数据过大");
				const header = await read(local, 30);
				if (header.readUInt32LE(0) !== 67324752 || header.readUInt16LE(8) !== method) throw new Error("存档本地索引无效");
				const start = local + 30 + header.readUInt16LE(26) + header.readUInt16LE(28);
				if (start + compressed > offset) throw new Error("存档条目越界");
				const payload = await read(start, compressed);
				const bytes = method === 0 ? payload : inflateSync(payload, { out: new Uint8Array(original) });
				if (bytes.length !== original) throw new Error("存档元数据大小不符");
				files[name] = bytes;
			}
			at += 46 + nameSize + extra + comment;
		}
		if (at !== directory.length) throw new Error("存档目录尾部无效");
		return parseSaveArchiveFiles(files);
	} finally {
		await file.close();
	}
}
async function* embeddedData(path, excluded) {
	const file = await open(path, "r");
	try {
		const stat = await file.stat(), tail = Buffer.alloc(Math.min(65557, stat.size));
		await file.read(tail, 0, tail.length, stat.size - tail.length);
		let end = -1;
		for (let i = tail.length - 22; i >= 0; i--) if (tail.readUInt32LE(i) === 101010256 && i + 22 + tail.readUInt16LE(i + 20) === tail.length) {
			end = i;
			break;
		}
		if (end < 0) throw new Error("存档目录无效");
		const size = tail.readUInt32LE(end + 12), offset = tail.readUInt32LE(end + 16);
		if (size > 4194304 || offset + size > stat.size - 22) throw new Error("存档目录过大");
		const directory = Buffer.alloc(size);
		await file.read(directory, 0, directory.length, offset);
		let at = 0;
		while (at < directory.length) {
			if (at + 46 > directory.length || directory.readUInt32LE(at) !== 33639248) throw new Error("存档目录无效");
			const nameSize = directory.readUInt16LE(at + 28), name = directory.toString("utf8", at + 46, at + 46 + nameSize), match = /^world-data\/(.+)\.bin$/.exec(name);
			if (at + 46 + nameSize + directory.readUInt16LE(at + 30) + directory.readUInt16LE(at + 32) > directory.length) throw new Error("存档目录越界");
			if (match && !excluded.has(match[1])) {
				const compressed = directory.readUInt32LE(at + 20), size = directory.readUInt32LE(at + 24), local = directory.readUInt32LE(at + 42), method = directory.readUInt16LE(at + 10);
				const header = Buffer.alloc(30);
				await file.read(header, 0, 30, local);
				const start = local + 30 + header.readUInt16LE(26) + header.readUInt16LE(28);
				if (header.readUInt32LE(0) !== 67324752 || ![0, 8].includes(method) || size > 67108864 || start + compressed > offset) throw new Error("区块存档越界");
				const input = compressed ? createReadStream(path, {
					start,
					end: start + compressed - 1,
					highWaterMark: 65536
				}) : void 0;
				try {
					if (method === 8 && input) {
						const inflated = createInflateRaw();
						input.on("error", (err) => inflated.destroy(err));
						yield {
							key: match[1],
							stream: input.pipe(inflated),
							size
						};
					} else yield {
						key: match[1],
						stream: input ?? (async function* () {})(),
						size
					};
				} finally {
					input?.destroy();
				}
			}
			at += 46 + nameSize + directory.readUInt16LE(at + 30) + directory.readUInt16LE(at + 32);
		}
	} finally {
		await file.close();
	}
}
async function writeSaveArchive(response, item, data, source) {
	let blocked = false, written = 0, error;
	const zip = new Zip((err, chunk, final) => {
		if (err) {
			error = err;
			return;
		}
		written += chunk.length;
		if (written > 402653184) {
			error = /* @__PURE__ */ new Error("存档导出超过预算");
			return;
		}
		if (!response.write(chunk)) blocked = true;
		if (final) response.end();
	});
	const drain = async () => {
		if (error) throw error;
		if (response.destroyed) throw new Error("导出连接关闭");
		if (!blocked) return;
		await new Promise((resolve, reject) => {
			const cleanup = () => {
				response.off("drain", done);
				response.off("close", closed);
				response.off("error", failed);
			};
			const done = () => {
				cleanup();
				blocked = false;
				resolve();
			};
			const closed = () => {
				cleanup();
				reject(/* @__PURE__ */ new Error("导出连接关闭"));
			};
			const failed = (err) => {
				cleanup();
				reject(err);
			};
			response.once("drain", done);
			response.once("close", closed);
			response.once("error", failed);
		});
	};
	try {
		const included = /* @__PURE__ */ new Set();
		for (const [name, bytes] of Object.entries(saveArchiveFiles(item))) {
			const entry = new ZipPassThrough(name);
			zip.add(entry);
			entry.push(bytes, true);
			await drain();
		}
		if (data && item.save.worldKey) for (const key of await data.keys(item.save.worldKey)) {
			const path = data.entryPath(item.save.worldKey, key), stat = await lstat(path);
			if (!stat.isFile() || stat.isSymbolicLink() || stat.size > 67108864) throw new Error("世界数据不可读");
			const entry = new ZipPassThrough("world-data/" + key + ".bin");
			zip.add(entry);
			await drain();
			let size = 0;
			for await (const bytes of createReadStream(path, { highWaterMark: 65536 })) {
				size += bytes.length;
				if (size > 67108864) throw new Error("世界数据过大");
				entry.push(bytes, false);
				await drain();
			}
			if (size !== stat.size) throw new Error("导出期间世界数据发生变化");
			entry.push(/* @__PURE__ */ new Uint8Array(), true);
			await drain();
			included.add(key);
		}
		if (source) for await (const embedded of embeddedData(source, included)) {
			const entry = new ZipPassThrough("world-data/" + embedded.key + ".bin");
			zip.add(entry);
			let size = 0;
			for await (const bytes of embedded.stream) {
				size += bytes.length;
				if (size > embedded.size) throw new Error("区块大小不符");
				entry.push(bytes, false);
				await drain();
			}
			if (size !== embedded.size) throw new Error("区块大小不符");
			entry.push(/* @__PURE__ */ new Uint8Array(), true);
			await drain();
		}
		zip.end();
		if (error) throw error;
	} catch (err) {
		zip.terminate();
		response.destroy();
		throw err;
	}
}
async function streamSaveArchive(response, item, data, source) {
	response.setHeader("Content-Type", "application/zip");
	response.setHeader("Cache-Control", "no-store");
	await writeSaveArchive(response, item, data, source);
}
// platforms/saves/local-saves.ts
/** Node 本地存档服务实现 */
var MAX_BYTES = MAX_SAVE_BYTES;
var VALID_ID = VALID_SAVE_ID;
var SaveError = class extends Error {
	status;
	constructor(message, status = 400) {
		super(message);
		this.status = status;
	}
};
var FileSaveService = class {
	worldData;
	directory;
	queue = Promise.resolve();
	constructor(directory) {
		this.directory = resolve(directory);
		this.worldData = new FileWorldData(join(this.directory, "world-data"));
	}
	async initialize() {
		await mkdir(this.directory, { recursive: true });
	}
	async scan() {
		await this.initialize();
		const entries = [];
		let unreadable = 0;
		for (const filename of await readdir(this.directory)) {
			if (!/\.sav$/i.test(filename)) continue;
			try {
				const item = await readSaveMetadata(join(this.directory, filename));
				if (entries.some((entry) => entry.item.id === item.id)) throw new Error("存档编号重复。");
				entries.push({
					filename,
					item
				});
			} catch {
				unreadable++;
			}
		}
		return {
			entries,
			unreadable
		};
	}
	async list() {
		const { entries, unreadable } = await this.scan();
		return {
			saves: entries.map((entry) => entry.item).sort((a, b) => b.updatedAt - a.updatedAt),
			unreadable,
			supportsPlayModes: true
		};
	}
	async exportEntry(id) {
		const entry = (await this.scan()).entries.find((entry) => entry.item.id === id);
		return entry ? {
			item: entry.item,
			path: join(this.directory, entry.filename)
		} : void 0;
	}
	serialized(action) {
		const result = this.queue.then(action);
		this.queue = result.catch(() => {});
		return result;
	}
	async write(filename, item, source) {
		const destination = join(this.directory, filename);
		const temporary = join(this.directory, `.${filename}.${randomUUID()}.tmp`);
		try {
			if (source) {
				const stream = createWriteStream(temporary, { flags: "wx" }), done = finished(stream);
				try {
					await writeSaveArchive(stream, item, void 0, source);
					await done;
				} catch (error) {
					stream.destroy();
					await done.catch(() => {});
					throw error;
				}
				const file = await open(temporary, "r+");
				try {
					await file.sync();
				} finally {
					await file.close();
				}
			} else {
				const file = await open(temporary, "wx");
				try {
					await file.writeFile(encodeSaveArchive(item));
					await file.sync();
				} finally {
					await file.close();
				}
			}
			await rename(temporary, destination);
		} finally {
			await unlink(temporary).catch(() => {});
		}
	}
	async put(save, name, id) {
		const valid = parseWorldSave(JSON.stringify(save));
		if (typeof name !== "string") throw new SaveError("存档名称无效。");
		if (id !== void 0 && (typeof id !== "string" || !VALID_ID.test(id))) throw new SaveError("存档编号无效。");
		return this.serialized(async () => {
			const { entries } = await this.scan();
			const previous = id ? entries.find((entry) => entry.item.id === id) : void 0;
			if (id && !previous) throw new SaveError("原存档已移动、删除或无法读取，请导出当前世界备份后重新导入。", 404);
			const nextId = previous?.item.id ?? randomUUID();
			const nextName = name.trim().slice(0, 80) || "未命名世界";
			const now = Date.now();
			const item = {
				id: nextId,
				name: nextName,
				createdAt: previous?.item.createdAt ?? now,
				updatedAt: now,
				save: {
					...valid,
					worldName: nextName
				}
			};
			const filename = saveFilename(nextName, nextId);
			if (previous?.filename !== filename) try {
				await lstat(join(this.directory, filename));
				throw new SaveError("目标存档文件已存在，无法覆盖。", 409);
			} catch (error) {
				if (error.code !== "ENOENT") throw error;
			}
			await this.write(filename, item, previous ? join(this.directory, previous.filename) : void 0);
			if (previous && previous.filename !== filename) await unlink(join(this.directory, previous.filename));
			return item;
		});
	}
	async rename(id, name) {
		if (typeof name !== "string" || !name.trim()) throw new SaveError("存档名称不能为空。");
		return this.serialized(async () => {
			const previous = (await this.scan()).entries.find((entry) => entry.item.id === id);
			if (!previous) throw new SaveError("原存档不存在。", 404);
			const nextName = name.trim().slice(0, 80), item = {
				...previous.item,
				name: nextName,
				updatedAt: Date.now(),
				save: {
					...previous.item.save,
					worldName: nextName
				}
			};
			const filename = saveFilename(nextName, item.id);
			if (previous.filename !== filename) try {
				await lstat(join(this.directory, filename));
				throw new SaveError("目标存档文件已存在，无法覆盖。", 409);
			} catch (error) {
				if (error.code !== "ENOENT") throw error;
			}
			await this.write(filename, item, join(this.directory, previous.filename));
			if (previous.filename !== filename) await unlink(join(this.directory, previous.filename));
			return item;
		});
	}
	async copyToLeisure(id, name) {
		if (typeof name !== "string" || !name.trim()) throw new SaveError("存档名称不能为空。");
		return this.serialized(async () => {
			const previous = (await this.scan()).entries.find((entry) => entry.item.id === id);
			if (!previous) throw new SaveError("原存档不存在。", 404);
			const nextName = name.trim().slice(0, 80), now = Date.now();
			const save = parseWorldSave(JSON.stringify({
				...previous.item.save,
				playMode: "leisure",
				worldName: nextName
			}));
			if (save.worldKey) {
				const source = save.worldKey;
				save.worldKey = randomUUID();
				await this.worldData.copyTo(source, save.worldKey);
			}
			const item = {
				id: randomUUID(),
				name: nextName,
				createdAt: now,
				updatedAt: now,
				save
			};
			await this.write(saveFilename(nextName, item.id), item, join(this.directory, previous.filename));
			return item;
		});
	}
};
async function readBody(request) {
	if (!request.headers["content-type"]?.startsWith("application/json")) throw new SaveError("请使用 JSON 存档请求。", 415);
	if (Number(request.headers["content-length"]) > MAX_BYTES) {
		request.resume();
		throw new SaveError("存档请求过大。", 413);
	}
	const chunks = [];
	let size = 0;
	for await (const chunk of request) {
		const buffer = Buffer.isBuffer(chunk) ? chunk : Buffer.from(chunk);
		size += buffer.length;
		if (size > MAX_BYTES) throw new SaveError("存档请求过大。", 413);
		chunks.push(buffer);
	}
	let data;
	try {
		data = JSON.parse(Buffer.concat(chunks).toString("utf8"));
	} catch {
		throw new SaveError("存档请求不是有效的 JSON。");
	}
	if (!data || typeof data !== "object" || Array.isArray(data)) throw new SaveError("存档请求格式无效。");
	return data;
}
function fileSaveMiddleware(service) {
	return (request, response, next) => {
		const path = request.url?.split("?")[0];
		if (path !== "/api/saves" && !path?.startsWith("/api/world-data") && !path?.startsWith("/api/saves/export/")) {
			next();
			return;
		}
		const send = (status, data) => {
			response.statusCode = status;
			response.setHeader("Content-Type", "application/json; charset=utf-8");
			response.setHeader("Cache-Control", "no-store");
			response.setHeader("X-Content-Type-Options", "nosniff");
			response.end(JSON.stringify(data));
		};
		(async () => {
			const remote = request.socket.remoteAddress;
			if (!remote || ![
				"127.0.0.1",
				"::1",
				"::ffff:127.0.0.1"
			].includes(remote)) throw new SaveError("存档服务仅接受本机访问。", 403);
			const origin = request.headers.origin;
			if (origin && new URL(origin).host !== request.headers.host || request.headers["sec-fetch-site"] === "cross-site") throw new SaveError("不接受其他网站的存档请求。", 403);
			if (path === "/api/world-data" && request.method === "GET") {
				send(200, { worldData: true });
				return;
			}
			if (path?.startsWith("/api/world-data/")) {
				const parts = path.slice(16).split("/");
				if (parts.length === 1 && request.method === "GET") {
					send(200, await service.worldData.keys(parts[0]));
					return;
				}
				if (parts.length !== 2) throw new SaveError("世界数据路径无效");
				const [world, key] = parts;
				if (request.method === "GET") {
					const bytes = await service.worldData.get(world, key);
					if (!bytes) {
						send(404, { error: "缓存不存在" });
						return;
					}
					response.setHeader("Content-Type", "application/octet-stream");
					response.setHeader("Cache-Control", "no-store");
					response.end(bytes);
					return;
				}
				if (request.method !== "PUT") throw new SaveError("世界数据操作无效", 405);
				if (Number(request.headers["content-length"]) > 67108864) throw new SaveError("世界数据过大", 413);
				const buffers = [];
				let size = 0;
				for await (const chunk of request) {
					size += chunk.length;
					if (size > 67108864) throw new SaveError("世界数据过大", 413);
					buffers.push(Buffer.from(chunk));
				}
				const bytes = Buffer.concat(buffers);
				decodeWorldData(bytes);
				await service.worldData.put(world, key, bytes);
				send(200, { saved: true });
				return;
			}
			if (path?.startsWith("/api/saves/export/") && request.method === "GET") {
				const id = path.slice(18), entry = await service.exportEntry(id);
				if (!entry) throw new SaveError("存档不存在", 404);
				await streamSaveArchive(response, entry.item, service.worldData, entry.path);
				return;
			}
			if (request.method === "GET" && path === "/api/saves") {
				send(200, await service.list());
				return;
			}
			if (request.method !== "POST") {
				response.setHeader("Allow", "GET, POST");
				throw new SaveError("不支持此存档操作。", 405);
			}
			const data = await readBody(request);
			if (data.operation === "rename") {
				send(200, await service.rename(data.id, data.name));
				return;
			}
			if (data.operation === "copyLeisure") {
				send(200, await service.copyToLeisure(data.id, data.name));
				return;
			}
			if (data.operation !== void 0) throw new SaveError("存档操作无效。");
			send(200, await service.put(data.save, data.name, data.id));
		})().catch((error) => {
			if (response.headersSent) {
				response.destroy();
				return;
			}
			send(error instanceof SaveError ? error.status : 400, { error: error.code ? "无法读写 userdata/saves，请检查目录权限和磁盘空间，或先导出存档文件。" : error instanceof Error ? error.message : "本地存档操作失败。" });
		});
	};
}
// platforms/windows/server.ts
/** 启动回环本地存档服务 */
async function startDesktopServer(root, directory) {
	const service = new FileSaveService(directory);
	await service.initialize();
	const saves = fileSaveMiddleware(service);
	const mods = new ModResourceService(resolve(directory, "../mods"));
	await mods.initialize();
	const modMiddleware = modResourceMiddleware(mods);
	const types = {
		".html": "text/html; charset=utf-8",
		".js": "text/javascript",
		".css": "text/css",
		".json": "application/json",
		".png": "image/png",
		".ttf": "font/ttf",
		".svg": "image/svg+xml",
		".ico": "image/x-icon"
	};
	const dist = resolve(root, "dist");
	const server = createServer((request, response) => {
		saves(request, response, () => modMiddleware(request, response, () => {
			(async () => {
				if (request.method !== "GET" && request.method !== "HEAD") {
					response.writeHead(405).end();
					return;
				}
				const path = decodeURIComponent(new URL(request.url ?? "/", "http://localhost").pathname);
				const target = resolve(dist, "." + (path === "/" ? "/index.html" : path));
				if (!target.startsWith(dist + sep)) {
					response.writeHead(403).end();
					return;
				}
				try {
					const body = await readFile(target);
					response.writeHead(200, {
						"Content-Type": types[extname(target)] ?? "application/octet-stream",
						"Cache-Control": "no-cache"
					});
					response.end(request.method === "HEAD" ? void 0 : body);
				} catch {
					response.writeHead(404).end();
				}
			})().catch(() => {
				if (!response.headersSent) response.writeHead(400);
				response.end();
			});
		}));
	});
	const sockets = /* @__PURE__ */ new Set();
	server.on("connection", (socket) => {
		sockets.add(socket);
		socket.once("close", () => sockets.delete(socket));
	});
	await new Promise((done, reject) => {
		server.once("error", reject);
		server.listen(0, "127.0.0.1", done);
	});
	const address = server.address();
	if (!address || typeof address === "string") throw new Error("无法启动本地存档服务。");
	return {
		server,
		url: `http://127.0.0.1:${address.port}/`,
		close() {
			server.close();
			for (const socket of sockets) socket.destroy();
		}
	};
}
export { CURRENT_RULE_ID, DEFAULT_CLIMATE_WEIGHTS, DEFAULT_GENERATION, FileSaveService, ModResourceService, decodeSaveArchive, fileSaveMiddleware, modResourceMiddleware, startDesktopServer };
