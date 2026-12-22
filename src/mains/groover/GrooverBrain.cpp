#include "GrooverRandomization.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace groover {
namespace {

int expand(const Tree& tree, const RankScratch& s, RankItem item, RankItem* out, int at)
{
    const Node& n = tree.nodes[item.node];
    if (item.pad > 0) {
        out[at++] = RankItem{item.node, static_cast<std::uint8_t>(item.pad - 1), false};
    }
    else if (n.childCount == 0) {
        out[at++] = RankItem{item.node, 0, true};
    }
    else {
        const int tallest = s.height[item.node] - 1;
        for (int c = n.childCount - 1; c >= 0; --c) {
            const int child = n.firstChild + c;
            out[at++] = RankItem{static_cast<std::uint16_t>(child),
                                 static_cast<std::uint8_t>(tallest - s.height[child]), false};
        }
    }
    return at;
}

int groupCount(int prime)
{ return prime <= 3 ? 1 : (prime - 1) / 2; }
int groupSize(int prime, int group)
{ return prime <= 3 ? prime : group + 1 < groupCount(prime) ? 2 : 3; }

struct Step {
    int prime;
    bool split;
};

struct Plan {
    std::array<Step, 12> steps{};
    int count = 0;
};

void addPrimes(Plan& plan, int n)
{
    for (int prime = 2; n > 1; ++prime) {
        for (; n % prime == 0; n /= prime) {
            if (groupCount(prime) > 1) { plan.steps[plan.count++] = Step{prime, true}; }
            plan.steps[plan.count++] = Step{prime, false};
        }
    }
}

void barlowGroups(const Params& p, Tree& tree)
{
    Plan plan;
    addPrimes(plan, p.bars);
    const int bars = plan.count;
    addPrimes(plan, p.beats);
    addPrimes(plan, p.rate);

    int begin = 0;
    int end = 1;
    for (int at = 0; at < plan.count; ++at) {
        const Step step = plan.steps[at];
        const int groups = groupCount(step.prime);
        const bool last = at + 1 == plan.count;
        const int next = tree.nodeCount;
        for (int node = begin; node < end; ++node) {
            const int count = step.split ? groups : groupSize(step.prime, (node - begin) % groups);
            if (last) {
                tree.pulseGroups[tree.pulseGroupCount++] = static_cast<std::uint16_t>(node);
                tree.nodes[node].childCount = static_cast<std::uint8_t>(count);
                continue;
            }
            tree.give(node, count, at < bars ? Role::Bar : Role::Group);
            for (int c = 0; step.split && c < count; ++c) {
                tree.span[tree.nodes[node].firstChild + c] =
                    tree.span[node] * groupSize(step.prime, c) / step.prime;
            }
        }
        begin = next;
        end = tree.nodeCount;
    }
}

void scampGroups(const Params& p, Tree& tree)
{
    if (p.bars > 1) { tree.give(0, p.bars, Role::Bar); }
    const int end = tree.nodeCount;
    for (int bar = end - p.bars; bar < end; ++bar) {
        if (p.grouping.pulses() > 0) {
            tree.scampBar(bar, p.grouping);
            continue;
        }
        tree.give(bar, p.beats * p.rate, Role::Group);
        for (int i = tree.nodes[bar].firstChild; i < tree.nodeCount; ++i) {
            tree.pulseGroups[tree.pulseGroupCount++] = static_cast<std::uint16_t>(i);
            tree.nodes[i].childCount = 1;
        }
    }
}

void build(const Params& p, Scratch& s)
{
    Tree& tree = s.tree;
    tree.clear();
    if (p.groupingMode == GroupingMode::Scamp) { scampGroups(p, tree); }
    else {
        barlowGroups(p, tree);
    }
    const int firstPulse = tree.pulseGroupCount > 0 ? tree.nodeCount : 0;
    if (firstPulse == 0) { tree.role[0] = Role::Pulse; }
    for (int c = 0; c < tree.pulseGroupCount; ++c) {
        const int pulseGroup = tree.pulseGroups[c];
        const int tuplet = s.pulseGroupSize[c];
        tree.give(pulseGroup, tuplet > 0 ? tuplet : tree.nodes[pulseGroup].childCount, Role::Pulse);
    }
    const int end = tree.nodeCount;
    for (int node = firstPulse; node < end; ++node) {
        tree.give(node, std::max<int>(1, s.ratchet[node - firstPulse]), Role::Hit);
    }
    tree.leafCount = tree.nodeCount - end;
    for (int i = 0; i < tree.leafCount; ++i) {
        tree.timeOf[end + i] = static_cast<std::uint16_t>(i);
    }
}

int rotated(int i, float rotation, int n)
{
    const int k = static_cast<int>(std::lround(rotation * static_cast<float>(n))) % n;
    return ((i - k) % n + n) % n;
}

float norm(int rank, int n)
{ return n > 1 ? static_cast<float>(rank) / static_cast<float>(n - 1) : 1.0F; }

float byRank(float amount, float r)
{ return 1.0F - std::fabs(amount) * (1.0F - (amount >= 0.0F ? r : 1.0F - r)); }

void shareRanks(const Params& p,
                Scratch& s,
                const Ranks& rank,
                float rotation,
                std::array<float, kMaxSlots>& out)
{
    const int n = s.tree.leafCount;
    const bool all = p.variationRange == VariationRange::AllSlots;
    std::fill_n(s.order.begin(), n, std::uint16_t{0});
    for (int j = 0; j < n; ++j) {
        if (all || s.selected[j]) { s.order[rank[rotated(j, rotation, n)]] = 1; }
    }
    int counted = 0;
    for (int r = 0; r < n; ++r) {
        counted += std::exchange(s.order[r], static_cast<std::uint16_t>(counted));
    }
    for (int j = 0; j < n; ++j) {
        out[j] = std::min(1.0F, norm(s.order[rank[rotated(j, rotation, n)]], counted));
    }
}

int roundedShare(float share, int n)
{ return static_cast<int>(std::lround(share * static_cast<float>(n))); }

void selectByDensity(const Params& p, Scratch& s)
{
    const int n = s.tree.leafCount;
    const Ranks& rank = rankFor(p, s, RankStage::Density);
    for (int i = 0; i < n; ++i) {
        s.order[n - 1 - rank[rotated(i, p.densityRotation, n)]] = static_cast<std::uint16_t>(i);
    }
    s.densityListCount = n;
    s.densitySelectedCount = roundedShare(p.density, n);
    s.densityOffset = roundedShare(1.0F - p.ceiling, n - s.densitySelectedCount);
    s.selected.reset();
    for (int i = s.densityOffset; i < s.densityOffset + s.densitySelectedCount; ++i) {
        s.selected.set(s.order[i]);
    }
}

void pass(const Params& p, Scratch& s, int index)
{
    build(p, s);
    rankLeaves(s.tree, s.ranker, s.rank);
    addRankNoise(p, s, index);
    if (index == static_cast<int>(p.thinningPosition)) { selectByDensity(p, s); }
}

void phraseGroups(const Params& p, const Tree& tree, Pattern& out)
{
    const double half = 0.5 * p.swing;
    double at = 0.0;
    int j = 0;
    for (int c = 0; c < tree.pulseGroupCount; ++c) {
        const Node& group = tree.nodes[tree.pulseGroups[c]];
        const int n = group.childCount;
        const bool inside = p.swingMode == SwingMode::Inside && n > 2;
        double edge = 1.0;
        double rest = 1.0;
        if (inside) {
            const double fromEach = n == 3 ? half / 2 : half;
            edge -= fromEach;
            rest += 2 * fromEach / (n - 2);
        }
        else if (n > 1) {
            edge += half;
            rest -= half / (n - 1);
        }
        for (int i = 0; i < n; ++i) {
            const double scale = i == 0 || (inside && i == n - 1) ? edge : rest;
            const double hit = tree.span[tree.hitOf(j)] * scale;
            const int hits = tree.nodes[group.firstChild + i].childCount;
            for (int h = 0; h < hits; ++h) {
                out.start[j++] = static_cast<float>(at);
                at += hit;
            }
        }
    }
}

void swingStarts(const Params& p, const Scratch& s, Pattern& out)
{
    const Tree& tree = s.tree;
    const int n = tree.leafCount;
    const int first = tree.hitOf(0);
    const auto writeStarts = [&](auto move) {
        tree.forEachStraightStart([&](int j, double at, double) { out.start[j] = move(at, j); });
    };
    const bool groups = p.swingMode == SwingMode::First || p.swingMode == SwingMode::Inside;
    if (p.swing == 0.0F || (groups && tree.pulseGroupCount == 0)) {
        writeStarts([](double at, int) { return static_cast<float>(at); });
    }
    else if (groups) {
        phraseGroups(p, tree, out);
    }
    else if (p.swingMode == SwingMode::Rank) {
        writeStarts([&](double at, int j) {
            const int into = first + (p.swing < 0.0F && j > 0 ? j - 1 : j);
            const float slot = static_cast<float>(tree.span[into]);
            return static_cast<float>(at) + p.swing * (1.0F - norm(s.rank[j], n)) * 0.5F * slot;
        });
    }
    else if (p.swingMode == SwingMode::Beat) {
        const int beats = p.bars * p.beats;
        const double scale = 0.5 * p.swing / beats;
        writeStarts([&](double at, int) {
            const double beat = at * beats;
            const int whole = static_cast<int>(beat);
            const int middle = whole + 1 - (whole % p.beats % 2);
            if (middle >= beats || !p.swingsBeat(middle)) { return static_cast<float>(at); }
            return static_cast<float>(at + scale * (1.0 - std::abs(beat - middle)));
        });
    }
    else {
        const int pairs = p.bars * p.beats * (p.swingMode == SwingMode::QuarterBeat ? 2 : 1);
        const double scale = 0.5 * p.swing / pairs;
        writeStarts([&](double at, int) {
            const double phase = at * pairs;
            return static_cast<float>(at + scale * std::abs(phase - std::round(phase)));
        });
    }
}

}  // namespace

void Tree::scampBar(int node, const ScampBar& bar)
{
    const double width = span[node];
    int at = 0;
    const auto grow = [&](auto& self, int group) -> int {
        const int entry = bar.nodes_[at++];
        int size = 0;
        if (entry > 0) {
            pulseGroups[pulseGroupCount++] = static_cast<std::uint16_t>(group);
            nodes[group].childCount = static_cast<std::uint8_t>(entry);
            size = entry;
        }
        else {
            give(group, -entry, Role::Group);
            for (int c = 0; c < -entry; ++c) {
                size += self(self, nodes[group].firstChild + c);
            }
        }
        span[group] = width * size / bar.pulses();
        return size;
    };
    grow(grow, node);
}

void Params::fitBeatPairs(const Loop& loop, int elapsed, bool playSync, bool measured) noexcept
{
    splitPairs.reset();
    const auto cut = [&](int beat) {
        if (swingsBeat(beat)) { splitPairs.set(static_cast<std::size_t>(beat)); }
    };
    cut(loop.first);
    cut(loop.at(loop.length));
    if (playSync) {
        const int position = elapsed % loop.patternLength;
        const int remaining = loop.patternLength - position + position % loop.length;
        if (remaining < loop.length) { cut(loop.at(remaining)); }
    }
    if (!measured && swing < 0.0F) { cut(loop.at(loop.beat(elapsed, playSync) + 1)); }
}

void Params::finishPair(const Params& playing, const Loop& loop, int step) noexcept
{
    if (swingMode != SwingMode::Beat && playing.swingMode != SwingMode::Beat) { return; }
    const int beat = loop.at(step);
    if (beats != playing.beats || (!playing.swingsBeat(beat) && !swingsBeat(beat))) { return; }
    swingMode = playing.swingMode;
    swing = playing.swing;
    splitPairs = playing.splitPairs;
}

void rankLeaves(const Tree& tree, RankScratch& s, std::array<std::uint16_t, kMaxSlots>& out)
{
    for (int i = tree.nodeCount - 1; i >= 0; --i) {
        const Node& n = tree.nodes[i];
        int h = 0;
        for (int c = 0; c < n.childCount; ++c) {
            h = std::max(h, s.height[n.firstChild + c] + 1);
        }
        s.height[i] = static_cast<std::uint8_t>(h);
    }
    int count = expand(tree, s, RankItem{0, 0, false}, s.current.data(), 0);
    while (!s.current[0].leaf) {
        int written = 0;
        for (int g = 0; g < count; ++g) {
            s.groupStart[g] = static_cast<std::uint16_t>(written);
            written = expand(tree, s, s.current[g], s.elements.data(), written);
            s.groupEnd[g] = static_cast<std::uint16_t>(written);
        }
        int at = 0;
        for (int g = 0; g < count; ++g) {
            s.next[at++] = s.elements[s.groupStart[g]++];
        }
        for (int g = 0; g < count; ++g) {
            if (s.groupStart[g] < s.groupEnd[g]) { s.next[at++] = s.elements[s.groupStart[g]++]; }
        }
        int longest = 0;
        for (int g = 0; g < count; ++g) {
            longest = std::max(longest, s.groupEnd[g] - s.groupStart[g]);
        }
        for (int m = longest; m > 0; --m) {
            for (int g = 0; g < count; ++g) {
                if (s.groupEnd[g] - s.groupStart[g] >= m) {
                    s.next[at++] = s.elements[s.groupEnd[g] - m];
                }
            }
        }
        s.current = s.next;
        count = at;
    }
    const int leaves = tree.leafCount;
    for (int i = 0; i < leaves; ++i) {
        const int slot = (tree.timeOf[s.current[i].node] + 1) % leaves;
        out[slot] = static_cast<std::uint16_t>(leaves - 1 - i);
    }
}

void compose(const Params& p, Scratch& s, Pattern& out)
{
    const Tree& tree = s.tree;
    s.pulseGroupSize.fill(0);
    s.ratchet.fill(0);
    s.selected.set();

    pass(p, s, 0);
    const Ranks& tupletRank = rankFor(p, s, RankStage::Tuplet);
    const int pulseGroups = tree.pulseGroupCount;
    const auto pulseGroup = [&tree](int c) -> const Node& {
        return tree.nodes[tree.pulseGroups[c]];
    };
    const auto pulseGroupRank = [&](int c) {
        return tupletRank[tree.timeOf[tree.nodes[pulseGroup(c).firstChild].firstChild]];
    };
    int leaves = tree.leafCount;
    std::fill_n(s.order.begin(), leaves, static_cast<std::uint16_t>(leaves));
    for (int c = 0; c < pulseGroups; ++c) {
        s.order[pulseGroupRank(rotated(c, p.tupletRotation, pulseGroups))] =
            static_cast<std::uint16_t>(c);
    }
    int tuplets = roundedShare(p.tupletDensity, pulseGroups);
    for (int r = 0; r < tree.leafCount && tuplets > 0; ++r) {
        const int c = s.order[r];
        if (c == tree.leafCount) { continue; }
        const int grow = p.tupletCount - pulseGroup(c).childCount;
        if (leaves + grow > kMaxSlots) { break; }
        s.pulseGroupSize[c] = static_cast<std::uint8_t>(p.tupletCount);
        leaves += grow;
        --tuplets;
    }
    const std::bitset<kMaxSlots> pulses = s.selected;
    for (int c = 0, pulse = 0, b = 0; c < pulseGroups; ++c) {
        const int count = pulseGroup(c).childCount;
        const int size = s.pulseGroupSize[c] > 0 ? s.pulseGroupSize[c] : count;
        for (int i = 0; i < size; ++i) {
            s.selected[b++] = pulses[pulse + i * count / size];
        }
        pulse += count;
    }

    pass(p, s, 1);
    const Ranks& ratchetRank = rankFor(p, s, RankStage::Ratchet);
    const int preRatchetSlotCount = tree.leafCount;
    s.inTuplet.reset();
    for (int c = 0, b = 0; c < pulseGroups; ++c) {
        const int count = pulseGroup(c).childCount;
        for (int i = 0; s.pulseGroupSize[c] > 0 && i < count; ++i) {
            s.inTuplet.set(b + i);
        }
        b += count;
    }
    int candidates = 0;
    for (int b = 0; b < preRatchetSlotCount; ++b) {
        s.ratchet[b] = s.selected[b] && !(p.tupletSlots == TupletSlots::Excluded && s.inTuplet[b]);
        candidates += s.ratchet[b];
    }
    leaves = preRatchetSlotCount;
    int ratchets = roundedShare(p.ratchetDensity, candidates);
    const auto unused = static_cast<std::uint16_t>(preRatchetSlotCount);
    for (int round = p.tupletSlots == TupletSlots::Preferred ? 0 : 1; round < 2; ++round) {
        int eligible = 0;
        for (int b = 0; b < preRatchetSlotCount; ++b) {
            if (s.ratchet[b] == 1 && (round == 1 || s.inTuplet[b])) {
                s.eligible[eligible++] = static_cast<std::uint16_t>(b);
            }
        }
        std::fill_n(s.order.begin(), preRatchetSlotCount, unused);
        for (int i = 0; i < eligible; ++i) {
            s.order[ratchetRank[s.eligible[rotated(i, p.ratchetRotation, eligible)]]] =
                s.eligible[i];
        }
        for (int i = 0; i < preRatchetSlotCount && ratchets > 0; ++i) {
            const int b = s.order[p.ratchetHighest ? preRatchetSlotCount - 1 - i : i];
            if (b == unused) { continue; }
            if (leaves + p.ratchetCount - 1 > kMaxSlots) { break; }
            s.ratchet[b] = static_cast<std::uint8_t>(p.ratchetCount);
            leaves += p.ratchetCount - 1;
            --ratchets;
        }
    }
    const std::bitset<kMaxSlots> slots = s.selected;
    for (int b = 0, j = 0; b < preRatchetSlotCount; ++b) {
        for (int hit = std::max<int>(1, s.ratchet[b]); hit > 0; --hit) {
            s.selected[j++] = slots[b];
        }
    }

    pass(p, s, 2);
    shareRanks(p, s, rankFor(p, s, RankStage::Velocity), p.velocityRotation, s.velocityShare);
    shareRanks(p, s, rankFor(p, s, RankStage::Duration), 0.0F, s.durationShare);
    const int n = tree.leafCount;
    swingStarts(p, s, out);

    double longestSlot = 1.0 / (static_cast<double>(p.bars * p.beats) * p.rate);
    for (int c = 0; c < pulseGroups; ++c) {
        longestSlot = std::max(longestSlot, tree.span[tree.pulseGroups[c]] / 2.0);
    }
    out.count = n;
    out.on.reset();
    for (int j = 0; j < n; ++j) {
        const float next = j + 1 < n ? out.start[j + 1] : 1.0F;
        const float length = next - out.start[j];
        const float r = s.velocityShare[j];
        const float target = 10.0F * (p.velocityDepth >= 0.0F ? r : 1.0F - r);
        out.velocity[j] = p.baseVelocity + std::fabs(p.velocityDepth) * (target - p.baseVelocity);
        const float share = gateShare(p.duration * byRank(p.durationSpread, s.durationShare[j]));
        out.duration[j] = std::min(10.0F, 10.0F * share * length / static_cast<float>(longestSlot));
        out.end[j] = out.start[j] + share * length;
        out.playProbability[j] = byRank(p.skip, norm(s.rank[j], n));
        out.on[j] = s.selected[j];
    }
}

void mark(const Scratch& s, const Pattern& pattern, Marks& out)
{
    const Tree& tree = s.tree;
    out.slotCount = pattern.count;
    for (int j = 0; j < pattern.count; ++j) {
        out.rank[j] = norm(s.rank[j], pattern.count);
    }
    out.densityListCount = out.densitySelectedCount = out.densityOffset = out.pulseGroupCount =
        out.tupletCount = out.ratchetCount = out.ratchetCandidateCount = 0;
    if (pattern.count == 0) { return; }
    const auto arcs = [&tree](int count, auto node, auto keep, std::array<Arc, kMaxSlots>& to,
                              int& kept) {
        double at = 0.0;
        for (int i = 0; i < count; ++i) {
            const double next = at + tree.span[node(i)];
            if (keep(i)) { to[kept++] = Arc{static_cast<float>(at), static_cast<float>(next)}; }
            at = next;
        }
    };
    const auto pulseGroup = [&tree](int c) { return tree.pulseGroups[c]; };
    arcs(
        tree.pulseGroupCount, pulseGroup, [](int) { return true; }, out.pulseGroups,
        out.pulseGroupCount);
    arcs(
        tree.pulseGroupCount, pulseGroup, [&s](int c) { return s.pulseGroupSize[c] > 0; },
        out.tuplets, out.tupletCount);
    const int firstPulse =
        tree.pulseGroupCount > 0 ? tree.nodes[tree.pulseGroups[0]].firstChild : 0;
    const int preRatchetSlotCount = tree.nodeCount - tree.leafCount - firstPulse;
    arcs(
        preRatchetSlotCount, [firstPulse](int b) { return firstPulse + b; },
        [&s](int b) { return s.ratchet[b] > 1; }, out.ratchets, out.ratchetCount);
    out.densityListCount = s.densityListCount;
    out.densitySelectedCount = s.densitySelectedCount;
    out.densityOffset = s.densityOffset;
    out.ratchetCandidateCount =
        static_cast<int>(std::count_if(s.ratchet.begin(), s.ratchet.begin() + preRatchetSlotCount,
                                       [](std::uint8_t count) { return count > 0; }));
}

int skipAllowance(const Pattern& pattern, Loop::Bounds bounds) noexcept
{
    float expected = 0.0F;
    for (int j = 0; j < pattern.count; ++j) {
        const auto slot = static_cast<std::size_t>(j);
        if (bounds.contains(pattern.start[slot]) && pattern.on[slot]) {
            expected += 1.0F - pattern.playProbability[slot];
        }
    }
    return static_cast<int>(std::ceil(expected - 1e-4F));
}

}  // namespace groover
