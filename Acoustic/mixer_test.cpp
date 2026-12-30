#include "AcousticMixer.h"

#include <cassert>

using nam_acoustic::Mixer;

int main(int argc, char** argv)
{
  assert(argc == 3);
  const std::string a = argv[1], b = argv[2];
  assert(a != b);
  Mixer mixer;
  constexpr int block = 64;
  std::array<double, block> input, left, right;
  double* source = input.data();
  double* output[]{left.data(), right.data()};
  std::array<Mixer::Mix, 2> mix{};
  // Compare both sides of a live routing change against continuously running references.
  for (const auto& second : {a, b})
  {
    mixer.Reset(48000., block);
    assert(mixer.Select({a, second}).status == Mixer::Status::SUCCESS);
    dsp::ImpulseResponse refA(a.c_str(), 48000.), refB(second.c_str(), 48000.), cascade(second.c_str(), 48000.);
    mix = {{{.5, -1.}, {-.75, 1.}}};
    for (int n = 0; n < 160; ++n)
    {
      for (int i = 0; i < block; ++i)
        input[i] = std::sin((n * block + i) * .072);
      const bool series = n >= 100 && n < 130;
      mixer.Process(source, output, 2, block, mix, true, 0., series);
      auto* first = refA.Process(&source, 1, block)[0];
      auto* parallel = refB.Process(&source, 1, block)[0];
      auto* chained = cascade.Process(&first, 1, block)[0];
      for (int i = 0; i < block; ++i)
      {
        const double fade = std::min(1., ((n - (series ? 100 : 130)) * block + i) / 480.);
        const double weight = n < 100 ? 0. : series ? fade : 1. - fade;
        assert(std::abs(left[i] - (1. - weight) * .5 * first[i]) < 1e-12);
        assert(std::abs(right[i] + .75 * ((1. - weight) * parallel[i] + weight * .5 * chained[i])) < 1e-12);
      }
    }
    mixer.Reset(48000., block);
    // Acoustic's makeup gain applies once to the wet chain, including with a dry blend.
    mixer.Process(source, output, 1, block, mix, true, .25, true, 2.);
    dsp::ImpulseResponse freshA(a.c_str(), 48000.), freshB(second.c_str(), 48000.);
    auto* first = freshA.Process(&source, 1, block)[0];
    auto* chained = freshB.Process(&first, 1, block)[0];
    for (int i = 0; i < block; ++i)
      assert(std::abs(left[i] - (.25 * input[i] - .75 * .75 * chained[i])) < 1e-12);
    mixer.Select({std::string{}, second});
    mixer.Reset(48000., block);
    mixer.Process(source, output, 2, block, mix, true, 0., true, 2.);
    dsp::ImpulseResponse onlyB(second.c_str(), 48000.);
    auto* single = onlyB.Process(&source, 1, block)[0];
    for (int i = 0; i < block; ++i)
      assert(left[i] == 0. && right[i] == -1.5 * single[i]);
    for (int n = 0; n < 10; ++n)
      mixer.Process(source, output, 2, block, mix, false, 0., true, 2.);
    assert(left == input && right == input);
  }
}
