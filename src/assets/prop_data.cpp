// assets/prop_data.cpp — see prop_data.h
#include "assets/prop_data.h"
#include "assets/prop_parts.h"
#include "assets/item_lowpoly_kit.h"
#include <map>
#include <set>
#include <mutex>

namespace dq {

using namespace lpi;

namespace {
vec3 v3(const json& j, vec3 d = vec3(0)) {
  if (!j.is_array() || j.size() < 3) return d;
  return vec3(j[0].get<float>(), j[1].get<float>(), j[2].get<float>());
}
struct Table { std::vector<std::string> names; std::map<std::string, DataProp> props; };
const Table& table() {
  static const Table T = [] {
    Table t;
    for (const char* file : {"props_space.json", "props_settle.json", "props_interior.json"}) {   // (the space furniture and the refiners; the settlements' kit; the rooms' small things)
    auto j = readJson(dataDir() / "space" / file);
    if (!j || !j->contains("props") || !(*j)["props"].is_object()) continue;
    for (auto& [name, d] : (*j)["props"].items()) {
      DataProp p; p.name = name;
      p.budget = d.value("budget", (size_t)600);
      p.lo = v3(d.value("lo", json()), vec3(-0.5f)); p.hi = v3(d.value("hi", json()), vec3(0.5f));
      p.wall = d.value("wall", false);
      p.paints = d.value("paints", json::object()); p.ops = d.value("ops", json::array());
      if (d.contains("open") && d["open"].is_object()) {
        const json& o = d["open"];
        if (o.contains("lid") && o["lid"].is_array() && o["lid"].size() >= 3) {   // a lid above the seam, hinged along its back top edge, thrown back
          p.opens = true; p.opening.parts = 1; p.opening.splitY = o["lid"][0].get<float>();
          p.opening.hinge[0] = {vec3(0, o["lid"][1].get<float>(), o["lid"][2].get<float>()), vec3(1, 0, 0), -1.95f};
        } else if (o.contains("doors") && o["doors"].is_array() && o["doors"].size() >= 3) {   // two doors on the front, hinged at its sides
          p.opens = true; p.opening.parts = 2; p.opening.doors = true; p.opening.splitY = o["doors"][0].get<float>();
          const float hx = o["doors"][1].get<float>(), hz = o["doors"][2].get<float>();
          p.opening.hinge[0] = {vec3(-hx, 0, hz), vec3(0, 1, 0), -1.9f};
          p.opening.hinge[1] = {vec3(hx, 0, hz), vec3(0, 1, 0), 1.9f};
        }
      }
      if (d.contains("spots") && d["spots"].is_object()) {
        for (const json& s : d["spots"].value("in", json::array())) p.spotsIn.push_back(v3(s));
        p.spotOut = v3(d["spots"].value("out", json()));
        p.spots = !p.spotsIn.empty();
      }
      t.names.push_back(name);
      t.props.emplace(name, std::move(p));
    }
    }
    return t;
  }();
  return T;
}

mat3 frame(const json& op) {
  const float y = glm::radians(op.value("yaw", 0.f)), t = glm::radians(op.value("tilt", 0.f)), r = glm::radians(op.value("roll", 0.f));
  mat4 m = glm::rotate(mat4(1), y, vec3(0, 1, 0)) * glm::rotate(mat4(1), t, vec3(1, 0, 0)) * glm::rotate(mat4(1), r, vec3(0, 0, 1));
  return mat3(m);
}

// a ring round `axis`: stations round a circle of radius R, each a small section r
void ring(Kit& K, vec3 c, vec3 axis, float R, float r, int paint, int n, int sides) {
  axis = glm::normalize(axis);
  vec3 A = glm::cross(axis, vec3(0, 1, 0)); if (glm::dot(A, A) < 1e-6f) A = glm::cross(axis, vec3(1, 0, 0));
  A = glm::normalize(A); const vec3 B = glm::cross(axis, A);
  std::vector<Sec> S; std::vector<int> seg;
  for (int i = 0; i <= n; i++) {
    const float a = TAU * i / n;
    const vec3 rad = A * std::cos(a) + B * std::sin(a);
    Sec s; s.c = c + rad * R; s.a = rad; s.d = axis; s.pts = ngon(sides, r, r, PI / sides); s.t = (float)i / n;
    S.push_back(s); seg.push_back(paint);
  }
  seg.pop_back();
  K.loft(S, seg, false, false);
}
}  // namespace

const std::vector<std::string>& dataPropNames() { return table().names; }
const DataProp* dataProp(const std::string& name) { auto it = table().props.find(name); return it == table().props.end() ? nullptr : &it->second; }

void buildDataProp(const DataProp& p, Kit& K) {
  std::map<std::string, int> paints;
  // only the paints its shapes use: every paint is a patch in the prop's picture, and a kit's whole palette on every prop
  // ran its picture past the atlas (planes read the wrong place)
  std::set<std::string> used;
  for (const json& op : p.ops) if (op.is_object()) for (const char* k : {"p", "t", "f", "e"}) if (op.contains(k) && op[k].is_string()) used.insert(op[k].get<std::string>());
  for (auto& [k, s] : p.paints.items()) {
    if (!used.count(k) && !paints.empty()) continue;   // (the first stays: a shape naming no paint takes it)
    int id = -1;
    if (s.contains("glow")) { const vec3 c = v3(s["glow"]); id = K.paint(glowP(voxRGBA((int)c.x, (int)c.y, (int)c.z))); }
    else if (s.contains("glass")) { const vec3 c = v3(s["glass"]); id = K.paint(glassP(voxRGBA((int)c.x, (int)c.y, (int)c.z))); }
    else {
      const std::string tile = s.value("tile", std::string("sk_skin_dark"));
      vec4 rect = prop::FULL;
      if (s.contains("rect") && s["rect"].is_array() && s["rect"].size() >= 4) rect = vec4(s["rect"][0].get<float>(), s["rect"][1].get<float>(), s["rect"][2].get<float>(), s["rect"][3].get<float>());
      id = prop::tilePaint(K, tile.c_str(), rect, voxRGBA(255, 0, 255), s.value("k", 1.f));   // (a picture missing shows magenta: test_lowpoly_props finds it flat)
    }
    paints[k] = id;
  }
  auto P = [&](const json& op, const char* key) { auto it = op.contains(key) && op[key].is_string() ? paints.find(op[key].get<std::string>()) : paints.end(); return it == paints.end() ? (paints.empty() ? 0 : paints.begin()->second) : it->second; };
  for (const json& op : p.ops) {
    if (!op.is_object()) continue;
    if (op.contains("box")) {
      const mat3 R = frame(op); const vec3 h = v3(op["h"], vec3(0.1f));
      K.box(v3(op["box"]), R * prop::X, R * prop::Z, R * prop::Y, vec3(h.x, h.z, h.y), op.value("ch", 0.01f), P(op, "p"), op.contains("e") ? P(op, "e") : -1);
    } else if (op.contains("pbox")) {
      const mat3 R = frame(op); const vec3 h = v3(op["h"], vec3(0.1f));
      prop::pbox(K, v3(op["pbox"]), R * prop::X, R * prop::Y, R * prop::Z, h, P(op, "p"), op.contains("t") ? P(op, "t") : P(op, "p"), op.contains("f") ? P(op, "f") : -1);
    } else if (op.contains("shaft")) {
      const json r = op.value("r", json::array({0.03, 0.03}));
      K.shaft(v3(op["shaft"]), v3(op["to"]), r[0].get<float>(), r.size() > 1 ? r[1].get<float>() : r[0].get<float>(), P(op, "p"), op.value("n", 6));
    } else if (op.contains("ball")) {
      K.ball(v3(op["ball"]), v3(op["r"], vec3(0.1f)), P(op, "p"), op.value("rings", 4), op.value("segs", 6));
    } else if (op.contains("ring")) {
      ring(K, v3(op["ring"]), v3(op.value("axis", json::array({0, 1, 0})), vec3(0, 1, 0)), op.value("R", 0.2f), op.value("r", 0.02f), P(op, "p"), op.value("n", 12), op.value("sides", 5));
    } else if (op.contains("quad") && op["quad"].is_array() && op["quad"].size() >= 4) {
      const vec3 a = v3(op["quad"][0]), b = v3(op["quad"][1]), c = v3(op["quad"][2]), d = v3(op["quad"][3]);
      prop::face(K, a, b, c, d, P(op, "p"), glm::normalize(glm::cross(b - a, d - a)));
    }
  }
}

} // namespace dq
