#pragma once
#include "vendor/cgltf.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <filesystem>
#include <set>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
namespace Bananas3D {
using Matrix = std::array<float, 16>;
inline Matrix Identity() {
  return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}
inline Matrix Multiply(const Matrix &a, const Matrix &b) {
  Matrix r{};
  for (int c = 0; c < 4; ++c)
    for (int y = 0; y < 4; ++y)
      for (int k = 0; k < 4; ++k)
        r[c * 4 + y] += a[k * 4 + y] * b[c * 4 + k];
  return r;
}
inline void Normalize(float *q) {
  double n = 0;
  for (int i = 0; i < 4; ++i)
    n += double(q[i]) * q[i];
  if (!std::isfinite(n) || n < 1e-12f)
    throw std::runtime_error("Invalid quaternion");
  for (int i = 0; i < 4; ++i)
    q[i] /= std::sqrt(n);
}
inline void Slerp(const float *a, const float *b, float t, float *out) {
  float dot = 0;
  for (int i = 0; i < 4; ++i)
    dot += a[i] * b[i];
  float sign = dot < 0 ? -1.f : 1.f;
  dot = std::min(1.f, std::abs(dot));
  float x = 1 - t, y = t;
  if (dot < 0.9995f) {
    float angle = std::acos(dot);
    x = std::sin((1 - t) * angle) / std::sin(angle);
    y = std::sin(t * angle) / std::sin(angle);
  }
  for (int i = 0; i < 4; ++i)
    out[i] = x * a[i] + y * sign * b[i];
  Normalize(out);
}
struct Vertex {
  std::array<float, 3> position{}, normal{0, 1, 0};
  std::array<float, 2> uv{};
  std::array<float, 4> joints{}, weights{};
};
struct Primitive {
  size_t node = 0;
  int material = -1;
  int wardrobe_group = 0; // 0 always visible, positive group is mutually exclusive.
  std::vector<Vertex> vertices;
  std::vector<unsigned> indices;
  std::vector<std::vector<std::array<float, 3>>> morphs, normals;
};
struct Pose {
  std::array<float, 3> t{0, 0, 0}, s{1, 1, 1};
  std::array<float, 4> r{0, 0, 0, 1};
  std::vector<float> weights;
};
struct Actor {
  std::shared_ptr<cgltf_data> data;
  std::vector<Primitive> primitives;
  std::vector<Pose> bind, pose, source;
  std::vector<Matrix> world;
  std::map<std::string, float> morph;
  std::map<size_t, std::array<float, 3>> proportions;
  int clip = -1;
  double time = 0, speed = 1, fade = 0, elapsed = 0;
  bool playing = false, loop = true;
  std::string file;
  std::set<int> wardrobe_groups;
  std::map<int,std::vector<std::pair<size_t,size_t>>> wardrobe_recipe;
  int wardrobe_selected=0;bool wardrobe_ready=false;
  size_t wardrobe_underlayer=0;
  std::vector<unsigned> wardrobe_original_indices;
  std::vector<uint16_t> wardrobe_occlusion;
  // Independently selectable physical outfit nodes and underlayer occlusion.
  static int Wardrobe_Group(const char* name){
    std::string n=name?name:"";
    if(n.size()<13||n.compare(0,9,"Wardrobe_")!=0||n[9]<'0'||n[9]>'9'||n[10]<'0'||n[10]>'9'||n[11]!='_')return 0;
    int id=(n[9]-'0')*10+n[10]-'0';return id>0&&id<=15?id:0;
  }
  void Load_Wardrobe_Masks(){
    if(wardrobe_groups.empty())return;
    size_t idx=primitives.size();
    for(size_t i=0;i<primitives.size();++i){auto*n=data->nodes[primitives[i].node].name;if(n&&std::string(n)=="Modest_Neutral_Underlayer"){if(idx!=primitives.size())return;idx=i;}}
    if(idx==primitives.size())return;
    auto path=std::filesystem::u8path(file);path.replace_extension(".wardrobe");std::ifstream in(path,std::ios::binary);
    char magic[4];uint8_t header[8];if(!in.read(magic,4)||!in.read(reinterpret_cast<char*>(header),8)||std::string(magic,4)!="KUWO")return;
    auto u32=[](const uint8_t*a){return uint32_t(a[0])|(uint32_t(a[1])<<8)|(uint32_t(a[2])<<16)|(uint32_t(a[3])<<24);};
    const uint32_t count=u32(header+4);if(u32(header)!=1||count!=primitives[idx].indices.size()/3)return;
    std::vector<uint16_t> mask(count);uint8_t q[2];uint16_t allowed=0;for(int id:wardrobe_groups)allowed|=uint16_t(1u<<id);
    for(auto& x:mask){if(!in.read(reinterpret_cast<char*>(q),2))return;x=uint16_t(q[0])|(uint16_t(q[1])<<8);if(x&~allowed)return;}
    if(in.peek()!=EOF)return;
    wardrobe_underlayer=idx;wardrobe_original_indices=primitives[idx].indices;wardrobe_occlusion=std::move(mask);wardrobe_ready=true;
  }
  bool Set_Wardrobe(int group){
    if(group<0||group>15||!wardrobe_ready||(group&&wardrobe_groups.count(group)==0))return false;
    if(group==wardrobe_selected)return true;
    std::vector<Primitive> next;
    try{if(group){for(auto item:wardrobe_recipe.at(group))next.push_back(Read_Primitive(item.first,item.second,true));}}
    catch(...){return false;}
    // All active garment primitives are appended after the stable body/underlayer.
    primitives.erase(std::remove_if(primitives.begin(),primitives.end(),[](const Primitive&p){return p.wardrobe_group!=0;}),primitives.end());
    auto&dst=primitives[wardrobe_underlayer].indices;dst.clear();dst.reserve(wardrobe_original_indices.size());
    for(size_t i=0;i<wardrobe_occlusion.size();++i)if(!(wardrobe_occlusion[i]&(uint16_t(1u<<group))))dst.insert(dst.end(),wardrobe_original_indices.begin()+i*3,wardrobe_original_indices.begin()+i*3+3);
    for(auto&piece:next)primitives.push_back(std::move(piece));
    wardrobe_selected=group;return true;
  }
  std::map<const cgltf_accessor *, std::vector<float>> accessors;
  const std::vector<float> &values(const cgltf_accessor *a) {
    auto it = accessors.find(a);
    if (it != accessors.end())
      return it->second;
    std::vector<float> v(a->count * cgltf_num_components(a->type));
    if (cgltf_accessor_unpack_floats(a, v.data(), v.size()) != v.size())
      throw std::runtime_error("Unreadable GLB accessor");
    for (float f : v)
      if (!std::isfinite(f))
        throw std::runtime_error("Nonfinite actor accessor");
    return accessors.emplace(a, std::move(v)).first->second;
  }
  static std::string Name(const char *name, size_t i) {
    return name && *name ? name : std::to_string(i);
  }
  Primitive Read_Primitive(size_t i,size_t j,bool release=false) {
        auto* raw=data.get();auto& n=raw->nodes[i];
        auto &in = n.mesh->primitives[j];
        if (in.type != cgltf_primitive_type_triangles)
          throw std::runtime_error("Actor requires triangle primitives");
        Primitive out;
        out.node = i;
        out.wardrobe_group=Wardrobe_Group(n.name);
        out.material = in.material ? int(in.material - raw->materials) : -1;
        const cgltf_accessor *pos = nullptr, *normal = nullptr, *uv = nullptr,
                             *joints = nullptr, *weights = nullptr;
        for (size_t k = 0; k < in.attributes_count; ++k) {
          auto &a = in.attributes[k];
          if ((a.type == cgltf_attribute_type_joints ||
               a.type == cgltf_attribute_type_weights) &&
              a.index != 0)
            throw std::runtime_error(
                "Actor supports four influences per vertex");
          if (a.type == cgltf_attribute_type_position)
            pos = a.data;
          if (a.type == cgltf_attribute_type_normal)
            normal = a.data;
          if (a.type == cgltf_attribute_type_texcoord && a.index == 0)
            uv = a.data;
          if (a.type == cgltf_attribute_type_joints)
            joints = a.data;
          if (a.type == cgltf_attribute_type_weights)
            weights = a.data;
        }
        if (!pos)
          throw std::runtime_error("Actor primitive has no positions");
        if (n.skin && (!joints || !weights))
          throw std::runtime_error("Skinned primitive missing joints/weights");
        out.vertices.resize(pos->count);
        for (size_t v = 0; v < pos->count; ++v) {
          auto &vert = out.vertices[v];
          auto copy = [&](const cgltf_accessor *a, float *dest, size_t count) {
            if (a) {
              if (a->count != pos->count ||
                  cgltf_num_components(a->type) != count)
                throw std::runtime_error("Actor attribute size mismatch");
              auto &f = values(a);
              std::copy_n(f.data() + v * count, count, dest);
            }
          };
          copy(pos, vert.position.data(), 3);
          copy(normal, vert.normal.data(), 3);
          copy(uv, vert.uv.data(), 2);
          copy(joints, vert.joints.data(), 4);
          copy(weights, vert.weights.data(), 4);
          if (n.skin) {
            float sum = 0;
            for (int z = 0; z < 4; ++z) {
              if (vert.weights[z] < 0 || !std::isfinite(vert.weights[z]) ||
                  vert.joints[z] < 0 || vert.joints[z] >= n.skin->joints_count ||
                  std::floor(vert.joints[z]) != vert.joints[z])
                throw std::runtime_error("Invalid skin weights/joint");
              sum += vert.weights[z];
            }
            if (!std::isfinite(sum) || sum <= 0)
              throw std::runtime_error("Unweighted skin vertex");
            for (float &w : vert.weights)
              w /= sum;
          }
        }
        if(in.indices&&in.indices->is_sparse)throw std::runtime_error("Sparse actor indices are unsupported");
        size_t count = in.indices ? in.indices->count : pos->count;
        if (count % 3)
          throw std::runtime_error("Incomplete actor triangle");
        for (size_t k = 0; k < count; ++k) {
          size_t idx =
              in.indices ? cgltf_accessor_read_index(in.indices, k) : k;
          if (idx >= pos->count)
            throw std::runtime_error("Actor index out of range");
          out.indices.push_back(unsigned(idx));
        }
        for (size_t m = 0; m < in.targets_count; ++m) {
          std::vector<std::array<float, 3>> delta(pos->count),
              ndelta(pos->count);
          auto &target = in.targets[m];
          for (size_t k = 0; k < target.attributes_count; ++k) {
            auto &a = target.attributes[k];
            if (a.type != cgltf_attribute_type_position &&
                a.type != cgltf_attribute_type_normal)
              continue;
            if (a.data->count != pos->count || a.data->type != cgltf_type_vec3)
              throw std::runtime_error("Morph size mismatch");
            auto &f = values(a.data);
            auto &dest =
                a.type == cgltf_attribute_type_position ? delta : ndelta;
            for (size_t v = 0; v < pos->count; ++v)
              std::copy_n(f.data() + v * 3, 3, dest[v].data());
          }
          out.morphs.push_back(std::move(delta));
          out.normals.push_back(std::move(ndelta));
        }
        if(release){
          for(size_t k=0;k<in.attributes_count;++k)accessors.erase(in.attributes[k].data);
          for(size_t m=0;m<in.targets_count;++m)for(size_t k=0;k<in.targets[m].attributes_count;++k)accessors.erase(in.targets[m].attributes[k].data);
        }
        return out;
  }
  explicit Actor(const std::string &path) : file(path) {
    cgltf_options options{};
    cgltf_data *raw = nullptr;
    if (cgltf_parse_file(&options, path.c_str(), &raw) != cgltf_result_success)
      throw std::runtime_error("Cannot parse glTF/GLB: " + path);
    data.reset(raw, cgltf_free);
    if (cgltf_load_buffers(&options, raw, path.c_str()) !=
            cgltf_result_success ||
        cgltf_validate(raw) != cgltf_result_success)
      throw std::runtime_error("Invalid/missing glTF buffers");
    if (raw->extensions_required_count)
      throw std::runtime_error(
          "Required glTF extensions are not supported by actor importer");
    bool modular=false;for(size_t i=0;i<raw->nodes_count;++i)if(Wardrobe_Group(raw->nodes[i].name)){modular=true;break;}
    // Modular actors load only visible wardrobe geometry, not all 13 outfits'
    // vertex/morph arrays. Original nonmodular importer validation unchanged.
    if(!modular)for (size_t i = 0; i < raw->accessors_count; ++i)values(raw->accessors + i);
    std::vector<bool> active(raw->nodes_count, true);
    auto scene =
        raw->scene ? raw->scene : (raw->scenes_count ? raw->scenes : nullptr);
    if (scene) {
      std::fill(active.begin(), active.end(), false);
      auto mark = [&](auto &&self, cgltf_node *n) -> void {
        size_t i = size_t(n - raw->nodes);
        if (active[i])
          return;
        active[i] = true;
        for (size_t j = 0; j < n->children_count; ++j)
          self(self, n->children[j]);
      };
      for (size_t i = 0; i < scene->nodes_count; ++i)
        mark(mark, scene->nodes[i]);
    }
    bind.resize(raw->nodes_count);
    world.resize(raw->nodes_count);
    for (size_t i = 0; i < raw->nodes_count; ++i) {
      auto &n = raw->nodes[i];
      auto &p = bind[i];
      std::copy(n.translation, n.translation + 3, p.t.begin());
      std::copy(n.scale, n.scale + 3, p.s.begin());
      std::copy(n.rotation, n.rotation + 4, p.r.begin());
      if (n.weights_count)
        p.weights.assign(n.weights, n.weights + n.weights_count);
      else if (n.mesh && n.mesh->weights_count)
        p.weights.assign(n.mesh->weights,
                         n.mesh->weights + n.mesh->weights_count);
      if (n.skin && n.skin->joints_count > 60)
        throw std::runtime_error("Actor skin exceeds 60 joints");
      if (!n.mesh || !active[i])
        continue;

      for(size_t j=0;j<n.mesh->primitives_count;++j){
        int group=Wardrobe_Group(n.name);
        if(group){wardrobe_groups.insert(group);wardrobe_recipe[group].push_back({i,j});}
        else primitives.push_back(Read_Primitive(i,j));
      }
    }
    if (primitives.empty())
      throw std::runtime_error("Actor contains no mesh primitives");
    for (size_t i = 0; i < raw->nodes_count; ++i) {
      const auto &n = raw->nodes[i];
      for (float f : n.translation) if (!std::isfinite(f)) throw std::runtime_error("Nonfinite actor translation");
      for (float f : n.rotation) if (!std::isfinite(f)) throw std::runtime_error("Nonfinite actor rotation");
      for (float f : n.scale) if (!std::isfinite(f)) throw std::runtime_error("Nonfinite actor scale");
      if (n.has_matrix) for (float f : n.matrix) if (!std::isfinite(f)) throw std::runtime_error("Nonfinite actor matrix");
      for (float f : bind[i].weights) if (!std::isfinite(f)) throw std::runtime_error("Nonfinite actor morph weight");
      if (!n.has_matrix) { auto q = bind[i].r; Normalize(q.data()); bind[i].r = q; }
    }
    for (size_t i = 0; i < raw->animations_count; ++i)
      for (size_t j = 0; j < raw->animations[i].channels_count; ++j) {
        auto &ch = raw->animations[i].channels[j];
        if (ch.target_node && ch.target_node->has_matrix)
          throw std::runtime_error(
              "Animated matrix node must be exported as TRS");
        if (!ch.target_node) continue;
        const auto &s = *ch.sampler;
        const auto &keys = values(s.input);
        if (s.input->type != cgltf_type_scalar || keys.empty())
          throw std::runtime_error("Animation requires scalar key times");
        for (size_t k = 0; k < keys.size(); ++k)
          if (keys[k] < 0 || (k && keys[k] <= keys[k-1]))
            throw std::runtime_error("Animation key times must be nonnegative and strictly increasing");
        size_t width = ch.target_path == cgltf_animation_path_type_rotation ? 4 : 3;
        if (ch.target_path == cgltf_animation_path_type_weights) {
          auto mesh = ch.target_node->mesh;
          if (!mesh || !mesh->primitives_count) throw std::runtime_error("Animated weights require a mesh");
          width = mesh->primitives[0].targets_count;
        }
        const auto &output = values(s.output);
        const size_t multiplier = s.interpolation == cgltf_interpolation_type_cubic_spline ? 3 : 1;
        if (!width || output.size() != keys.size() * width * multiplier)
          throw std::runtime_error("Animation output size mismatch");
        if (ch.target_path == cgltf_animation_path_type_rotation)
          for (size_t k = 0; k < keys.size(); ++k) {
            float q[4]; std::copy_n(output.data() + k * width * multiplier + (multiplier == 3 ? width : 0), 4, q);
            Normalize(q);
          }
      }
    pose = bind;
    Evaluate();
    Load_Wardrobe_Masks();
  }
  std::string ClipName(size_t i) const {
    return Name(data->animations[i].name, i);
  }
  size_t Node(const std::string &name) const {
    for (size_t i = 0; i < data->nodes_count; ++i)
      if (Name(data->nodes[i].name, i) == name)
        return i;
    throw std::runtime_error("Unknown actor bone/node: " + name);
  }
  double Duration(size_t i) {
    double duration = 0;
    auto &a = data->animations[i];
    for (size_t k = 0; k < a.samplers_count; ++k) {
      auto &v = values(a.samplers[k].input);
      if (!v.empty())
        duration = std::max(duration, double(v.back()));
    }
    return duration;
  }
  void Play(const std::string &name, double blend) {
    int selected = -1;
    for (size_t i = 0; i < data->animations_count; ++i)
      if (ClipName(i) == name)
        selected = int(i);
    if (selected < 0 || !std::isfinite(blend) || blend < 0)
      throw std::runtime_error("Unknown clip/invalid blend duration");
    source = pose;
    clip = selected;
    time = 0;
    fade = blend;
    elapsed = 0;
    playing = true;
    Evaluate();
  }
  void Step(double dt) {
    if (!std::isfinite(dt) || dt < 0)
      throw std::runtime_error("Actor delta must be finite and nonnegative");
    if (playing) {
      if (!std::isfinite(time + dt * speed) || !std::isfinite(elapsed + dt))
        throw std::runtime_error("Actor time overflow");
      time += dt * speed;
      elapsed += dt;
    }
    Evaluate();
  }
  void Evaluate() {
    pose = bind;
    if (clip >= 0) {
      auto &anim = data->animations[clip];
      double duration = Duration(clip);
      double t = loop && duration > 0 ? std::fmod(time, duration)
                                      : std::min(time, duration);
      for (size_t c = 0; c < anim.channels_count; ++c) {
        auto &ch = anim.channels[c];
        if (!ch.target_node)
          continue;
        auto &s = *ch.sampler;
        auto &keys = values(s.input);
        auto &v = values(s.output);
        if (keys.empty())
          continue;
        size_t a = 0;
        while (a + 1 < keys.size() && keys[a + 1] <= t)
          ++a;
        size_t b = std::min(a + 1, keys.size() - 1);
        float dt = keys[b] - keys[a];
        float alpha =
            dt > 0 ? std::clamp(float((t - keys[a]) / dt), 0.f, 1.f) : 0;
        auto &p = pose[size_t(ch.target_node - data->nodes)];
        bool rotation = ch.target_path == cgltf_animation_path_type_rotation;
        size_t width = rotation ? 4 : 3;
        if (ch.target_path == cgltf_animation_path_type_weights) {
          if (!ch.target_node->mesh)
            continue;
          width = ch.target_node->mesh->primitives[0].targets_count;
          p.weights.resize(width);
        }
        if (!width)
          continue;
        std::vector<float> result(width);
        bool cubic = s.interpolation == cgltf_interpolation_type_cubic_spline;
        size_t stride = width * (cubic ? 3 : 1);
        if (v.size() < keys.size() * stride)
          throw std::runtime_error("Animation output size mismatch");
        const float *av = v.data() + a * stride + (cubic ? width : 0),
                    *bv = v.data() + b * stride + (cubic ? width : 0);
        if (s.interpolation == cgltf_interpolation_type_step)
          std::copy_n(av, width, result.data());
        else if (cubic) {
          float u = alpha, u2 = u * u, u3 = u2 * u;
          for (size_t k = 0; k < width; ++k)
            result[k] = (2 * u3 - 3 * u2 + 1) * av[k] +
                        (u3 - 2 * u2 + u) * dt * av[width + k] +
                        (-2 * u3 + 3 * u2) * bv[k] +
                        (u3 - u2) * dt * bv[ptrdiff_t(k) - ptrdiff_t(width)];
          if (rotation)
            Normalize(result.data());
        } else if (rotation)
          Slerp(av, bv, alpha, result.data());
        else
          for (size_t k = 0; k < width; ++k)
            result[k] = av[k] + (bv[k] - av[k]) * alpha;
        if (rotation)
          std::copy_n(result.data(), 4, p.r.data());
        else if (ch.target_path == cgltf_animation_path_type_translation)
          std::copy_n(result.data(), 3, p.t.data());
        else if (ch.target_path == cgltf_animation_path_type_scale)
          std::copy_n(result.data(), 3, p.s.data());
        else if (ch.target_path == cgltf_animation_path_type_weights)
          p.weights = result;
      }
    }
    float blend = fade > 0 ? float(std::min(1.0, elapsed / fade)) : 1;
    if (blend < 1 && source.size() == pose.size())
      for (size_t i = 0; i < pose.size(); ++i) {
        for (int k = 0; k < 3; ++k) {
          pose[i].t[k] =
              source[i].t[k] + (pose[i].t[k] - source[i].t[k]) * blend;
          pose[i].s[k] =
              source[i].s[k] + (pose[i].s[k] - source[i].s[k]) * blend;
        }
        float q[4];
        Slerp(source[i].r.data(), pose[i].r.data(), blend, q);
        std::copy_n(q, 4, pose[i].r.data());
        for (size_t k = 0; k < pose[i].weights.size(); ++k) {
          float from = k < source[i].weights.size() ? source[i].weights[k] : 0;
          pose[i].weights[k] = from + (pose[i].weights[k] - from) * blend;
        }
      }
    std::vector<int> visited(pose.size());
    auto visit = [&](auto &&self, size_t i) -> void {
      if (visited[i] == 2)
        return;
      if (visited[i] == 1)
        throw std::runtime_error("Cyclic actor hierarchy");
      visited[i] = 1;
      auto n = data->nodes[i];
      std::copy(pose[i].t.begin(), pose[i].t.end(), n.translation);
      std::copy(pose[i].r.begin(), pose[i].r.end(), n.rotation);
      std::copy(pose[i].s.begin(), pose[i].s.end(), n.scale);
      auto prop = proportions.find(i);
      if (prop != proportions.end())
        for (int k = 0; k < 3; ++k)
          n.scale[k] *= prop->second[k];
      Matrix local;
      cgltf_node_transform_local(&n, local.data());
      if(n.has_matrix&&prop!=proportions.end())for(int c=0;c<3;++c)for(int r=0;r<4;++r)local[c*4+r]*=prop->second[c];
      world[i] = local;
      if (n.parent) {
        size_t parent = size_t(n.parent - data->nodes);
        self(self, parent);
        world[i] = Multiply(world[parent], local);
      }
      visited[i] = 2;
    };
    for (size_t i = 0; i < pose.size(); ++i)
      visit(visit, i);
  }
  std::vector<Matrix> Palette(const Primitive &p) {
    auto &node = data->nodes[p.node];
    if (!node.skin)
      return {world[p.node]};
    std::vector<Matrix> result;
    for (size_t i = 0; i < node.skin->joints_count; ++i) {
      Matrix inverse = Identity();
      if (node.skin->inverse_bind_matrices) {
        auto &v = values(node.skin->inverse_bind_matrices);
        std::copy_n(v.data() + i * 16, 16, inverse.data());
      }
      result.push_back(
          Multiply(world[size_t(node.skin->joints[i] - data->nodes)], inverse));
    }
    return result;
  }
  std::vector<float> Morph_Weights(const Primitive &p) const {
    std::vector<float> values(p.morphs.size());
    auto mesh = data->nodes[p.node].mesh;
    for (size_t m=0; m<values.size(); ++m) {
      float w=m<pose[p.node].weights.size()?pose[p.node].weights[m]:0;
      const auto name=m<mesh->target_names_count?Name(mesh->target_names[m],m):std::to_string(m);
      auto it=morph.find(name); if(it!=morph.end())w=it->second;
      values[m]=w;
    }
    return values;
  }
  Vertex Morphed(const Primitive &p,size_t index,const std::vector<float>& weights) const {
    auto v=p.vertices[index];
    for(size_t m=0;m<weights.size();++m) {
      float w=weights[m];if(w==0)continue;
      for(int k=0;k<3;++k){v.position[k]+=p.morphs[m][index][k]*w;v.normal[k]+=p.normals[m][index][k]*w;}
    }
    if (!data->nodes[p.node].skin) {
      v.joints = {0, 0, 0, 0};
      v.weights = {1, 0, 0, 0};
    }
    return v;
  }
  Vertex Morphed(const Primitive &p,size_t index) const {return Morphed(p,index,Morph_Weights(p));}
};
} // namespace Bananas3D
