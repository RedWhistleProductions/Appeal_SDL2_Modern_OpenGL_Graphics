#include "../src/Actor.h"
#include <iostream>
#include <limits>
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x))                                                                  \
      throw std::runtime_error("Failed: " #x);                                 \
  } while (0)
bool near(float a, float b) { return std::abs(a - b) < 1e-4f; }
int main(int argc, char **argv) try {
  CHECK(argc >= 2);
  if (argc == 3) {
    try { Bananas3D::Actor invalid(argv[1]); }
    catch (const std::exception &e) { std::cout << "REJECTED: " << e.what() << '\n'; return 0; }
    throw std::runtime_error("Malformed actor accepted");
  }
  Bananas3D::Actor a(argv[1]);
  CHECK(a.data->nodes_count == 3);
  CHECK(a.primitives.size() == 1);
  CHECK(a.data->animations_count == 5);
  auto &p = a.primitives[0];
  CHECK(near(p.vertices[0].weights[0], .5f));
  CHECK(near(p.vertices[0].weights[1], .5f));
  auto rest = a.Palette(p);
  CHECK(near(rest[0][12], 0));
  CHECK(near(rest[1][12], 0));
  CHECK(near(a.world[0][12], .25f));
  a.Play("Move", 0);
  a.Step(1);
  CHECK(near(a.Palette(p)[1][12], 1));
  CHECK(near(a.world[1][12], 1.25f));
  a.Play("Step", 0);
  a.Step(.5);
  CHECK(near(a.Palette(p)[1][12], 0));
  a.Step(.5);
  CHECK(near(a.Palette(p)[1][12], 1));
  a.Play("Cubic", 0);
  a.Step(.5);
  CHECK(near(a.Palette(p)[1][12], .5));
  a.Play("Morph", 0);
  a.Step(.5);
  CHECK(near(a.Morphed(p, 0).position[0], -.7f));
  a.Play("Move", 0);
  a.Step(1);
  a.morph["Wide"] = 1;
  CHECK(near(a.Morphed(p, 0).position[0], -.6f));
  a.Play("Turn", 1);
  CHECK(near(a.world[1][12], 1.25f));
  a.Step(.5);
  CHECK(near(a.world[1][12], .75f));
  a.Step(.5);
  CHECK(near(a.world[1][12], .25f));
  CHECK(near(a.pose[1].r[2], std::sqrt(.5f)));
  // Rotation must propagate through the hierarchy and inverse bind palette.
  CHECK(near(a.world[1][0], 0));
  CHECK(near(a.world[1][1], 1));
  CHECK(near(a.Palette(p)[1][13], -.25f));
  Bananas3D::Actor independent(argv[1]);
  independent.Play("Cubic", 0); independent.loop = false; independent.Step(4);
  CHECK(near(independent.Palette(independent.primitives[0])[1][12], 1));
  CHECK(near(a.pose[1].r[2], std::sqrt(.5f)));
  // Interrupt a transition: the newly captured source must be continuous.
  a.Play("Move", 1); a.Step(.25);
  auto interrupted = a.world[1];
  a.Play("Cubic", .5);
  for (size_t k=0;k<16;++k) CHECK(near(a.world[1][k], interrupted[k]));
  a.Step(.5);
  CHECK(near(a.Palette(p)[1][12], .5f));
  // Morph normals accumulate alongside positions, before skinning.
  a.primitives[0].normals[0][0] = {.5f, -.25f, 0};
  a.morph["Wide"] = .5f;
  auto morphed = a.Morphed(p, 0);
  CHECK(near(morphed.normal[0], .25f));
  CHECK(near(morphed.normal[1], -.125f));
  CHECK(near(morphed.normal[2], 1));
  a.Play("Move", 0);
  a.Step(2.5);
  CHECK(near(a.Palette(p)[1][12], .5f));
  a.loop = false;
  a.time = 3;
  a.Evaluate();
  CHECK(near(a.Palette(p)[1][12], 0));
  a.playing = false;
  auto time = a.time;
  a.Step(1);
  CHECK(a.time == time);
  bool rejected = false;
  try {
    a.Step(-1);
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  rejected = false;
  try {
    a.Play("missing", 0);
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  CHECK(a.ClipName(a.clip) == "Move");
  rejected = false;
  try {
    a.Node("missing");
  } catch (...) {
    rejected = true;
  }
  CHECK(rejected);
  a.proportions[0] = {2, 1, 1};
  a.Evaluate();
  CHECK(near(a.world[0][0], 2));
  auto &root=a.data->nodes[0];root.has_matrix=1;auto matrix=Bananas3D::Identity();matrix[12]=.25f;std::copy(matrix.begin(),matrix.end(),root.matrix);a.Evaluate();CHECK(near(a.world[0][0],2));CHECK(near(a.world[0][12],.25f));
  std::cout << "ACTOR_POSE_TESTS_PASSED\n";
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
