#include "GrooverGrouping.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

namespace groover {
namespace {

struct Expression {
    int pulses = 0;
    std::vector<std::int8_t> nodes;

    bool multiply(const Expression& right)
    {
        pulses *= right.pulses;
        if (pulses > kMaxBarPulses) { return false; }
        std::vector<std::int8_t> product;
        for (const auto n : nodes) {
            if (n < 0) { product.push_back(n); }
            if (n > 1) { product.push_back(static_cast<std::int8_t>(-n)); }
            for (int i = 0; i < n; ++i) {
                product.insert(product.end(), right.nodes.begin(), right.nodes.end());
            }
        }
        nodes = std::move(product);
        return true;
    }
};

constexpr std::size_t kMaxGroupingBytes = 512;

struct Tail {
    bool missing = false;
    int weight = 1;
    std::string close;
};

struct Parser {
    std::string_view input;
    std::string& spelling;
    Tail* tail = nullptr;

    void skipSpace()
    { input.remove_prefix(std::min(input.size(), input.find_first_not_of(" \t\n\r"))); }

    bool take(char token)
    {
        skipSpace();
        if (input.starts_with(token)) { input.remove_prefix(1); }
        else if (token == '*' && input.starts_with("×")) {
            input.remove_prefix(std::string_view("×").size());
        }
        else {
            return false;
        }
        spelling += token;
        return true;
    }

    bool factor(Expression& value, int depth)
    {
        if (take('(')) {
            if (depth >= kMaxBarPulses || !sum(value, depth + 1)) { return false; }
            if (take(')')) { return true; }
            if (!tail || !input.empty()) { return false; }
            tail->close += ')';
            return true;
        }
        if (tail && input.empty()) {
            tail->missing = true;
            return true;
        }
        const auto parsed =
            std::from_chars(input.data(), input.data() + input.size(), value.pulses);
        if (parsed.ec != std::errc{} || value.pulses < 1 || value.pulses > kMaxBarPulses) {
            return false;
        }
        const auto digits = static_cast<std::size_t>(parsed.ptr - input.data());
        spelling += input.substr(0, digits);
        input.remove_prefix(digits);
        value.nodes.push_back(static_cast<std::int8_t>(value.pulses));
        return true;
    }

    bool sum(Expression& value, int depth)
    {
        int count = 0;
        do {
            Expression term;
            if (!factor(term, depth)) { return false; }
            while (take('*')) {
                Expression right;
                if (!factor(right, depth)) { return false; }
                if (tail && (tail->missing || !tail->close.empty())) {
                    tail->weight = std::min(kMaxBarPulses + 1, tail->weight * term.pulses);
                }
                if (right.pulses == 0) { term = {}; }
                else if (!term.multiply(right)) {
                    return false;
                }
            }
            value.pulses += term.pulses;
            if (value.pulses > kMaxBarPulses) { return false; }
            value.nodes.insert(value.nodes.end(), term.nodes.begin(), term.nodes.end());
            ++count;
        } while (take('+'));
        if (count > 1) {
            value.nodes.insert(value.nodes.begin(), static_cast<std::int8_t>(-count));
        }
        return true;
    }
};

}  // namespace

std::optional<Grouping> parseGrouping(std::string_view text)
{
    if (text.size() > kMaxGroupingBytes) { return std::nullopt; }
    Grouping grouping;
    Parser parser{text, grouping.text};
    parser.skipSpace();
    if (parser.input.empty()) { return grouping; }
    Expression result;
    if (!parser.sum(result, 0) || !parser.input.empty()) { return std::nullopt; }
    grouping.bar.pulses_ = static_cast<std::uint8_t>(result.pulses);
    std::copy(result.nodes.begin(), result.nodes.end(), grouping.bar.nodes_.begin());
    return grouping;
}

constexpr std::array kGroupingSuggestions{
    GroupingSuggestion{"2+1", "Zhok (notated)", "Moldavian klezmer"},
    GroupingSuggestion{"1+2", "Tisra chapu", "Carnatic"},
    GroupingSuggestion{"2+3", "Paydushko", "Balkan"},
    GroupingSuggestion{"2+3", "Rustem", "Romanian"},
    GroupingSuggestion{"2+3", "Türk aksağı", "Turkish"},
    GroupingSuggestion{"2+3", "Khanda chapu", "Carnatic"},
    GroupingSuggestion{"1+2+2", "Zortziko (5/8)", "Basque"},
    GroupingSuggestion{"3+3", "Dadra", "Hindustani"},
    GroupingSuggestion{"2+4", "Rupaka tala", "Carnatic"},
    GroupingSuggestion{"3+1+2", "Tisra Jhampa tala", "Carnatic"},
    GroupingSuggestion{"3+2+2", "Lesnoto, Kalamatianos", "Balkan"},
    GroupingSuggestion{"3+2+2", "Dawr hindi", "Arabic"},
    GroupingSuggestion{"3+2+2", "Rupak, Pashto", "Hindustani"},
    GroupingSuggestion{"3+2+2", "Misra chapu, Triputa tala", "Carnatic"},
    GroupingSuggestion{"3+2+2", "Tivra", "Hindustani dhrupad"},
    GroupingSuggestion{"2+2+3", "Rachenitsa, Mandilatos", "Balkan"},
    GroupingSuggestion{"2+2+3", "Geamparale", "Romanian"},
    GroupingSuggestion{"2+2+3", "Devr-i Turan", "Turkish"},
    GroupingSuggestion{"2+2+3", "Laz", "Black Sea Turkish"},
    GroupingSuggestion{"2+2+1+2", "Elenino horo (7/8)", "Bulgarian"},
    GroupingSuggestion{"4+1+2", "Chaturasra Jhampa tala", "Carnatic"},
    GroupingSuggestion{"4+3", "Viloma chapu", "Carnatic"},
    GroupingSuggestion{"3+3+2", "Tresillo", "Afro-Cuban"},
    GroupingSuggestion{"3+3+2", "Malfuf", "Arabic"},
    GroupingSuggestion{"3+3+2", "Bulgar", "Klezmer"},
    GroupingSuggestion{"3+3+2", "Tango 3-3-2", "Argentine"},
    GroupingSuggestion{"3+3+2", "Baião tresillo", "Brazilian"},
    GroupingSuggestion{"3+5", "Charleston", "Jazz"},
    GroupingSuggestion{"3+1+2+2", "Habanera", "Afro-Cuban"},
    GroupingSuggestion{"3+1+2+2", "Milonga (habanera form)", "Río de la Plata"},
    GroupingSuggestion{"2+1+2+1+2", "Cinquillo", "Afro-Cuban"},
    GroupingSuggestion{"4+4", "Keherwa", "Hindustani"},
    GroupingSuggestion{"4+2+2", "Adi tala", "Carnatic"},
    GroupingSuggestion{"1+2+1+2+2", "Maqsum, Baladi, Sa‘idi (basic)", "Arabic"},
    GroupingSuggestion{"5+1+2", "Khanda Jhampa tala", "Carnatic"},
    GroupingSuggestion{"2+2+2+3", "Daychovo", "Balkan"},
    GroupingSuggestion{"2+2+2+3", "Cadâneasca, Șchioapa", "Romanian"},
    GroupingSuggestion{"2+2+2+3", "Karsilama", "Turkish"},
    GroupingSuggestion{"2+2+2+3", "Aqsaq", "Arabic"},
    GroupingSuggestion{"2+2+2+3", "Zeibekiko (common)", "Greek / Anatolian"},
    GroupingSuggestion{"2+3+2+2", "Grancharsko", "Balkan"},
    GroupingSuggestion{"5+4", "Raks aksağı", "Turkish"},
    GroupingSuggestion{"2+1+1+2+1+2", "Evfer (basic strokes)", "Turkish"},
    GroupingSuggestion{"4+5", "Sankirna chapu (two beats)", "Carnatic"},
    GroupingSuggestion{"2+3+2+3", "Jhaptaal", "Hindustani"},
    GroupingSuggestion{"2+2+2+2+2", "Sooltaal", "Hindustani"},
    GroupingSuggestion{"4+2+4", "Matya tala", "Carnatic"},
    GroupingSuggestion{"7+1+2", "Misra Jhampa tala", "Carnatic"},
    GroupingSuggestion{"3+2+2+3", "Sama'i thaqil, Jurjina", "Arabic"},
    GroupingSuggestion{"3+2+2+3", "Curcuna", "Turkish"},
    GroupingSuggestion{"3+2+3+2", "Eotmori", "Korean"},
    GroupingSuggestion{"2+2+3+2+2", "Kopanitsa", "Balkan"},
    GroupingSuggestion{"2+2+3+2+3", "Son clave 3-2 (12/8)", "Afro-Cuban"},
    GroupingSuggestion{"2+3+2+2+3", "Rumba clave 3-2 (12/8)", "Afro-Cuban"},
    GroupingSuggestion{"2+2+1+2+2+2+1", "Standard bell pattern", "West African"},
    GroupingSuggestion{"2+2+1+2+2+2+1", "Agbadza bell", "Ewe"},
    GroupingSuggestion{"2+2+1+2+2+2+1", "Bembé bell (standard)", "Afro-Cuban"},
    GroupingSuggestion{"3+3+2+2+2", "Bulerías from 12", "Flamenco"},
    GroupingSuggestion{"2+2+3+3+2", "Seguiriya", "Flamenco"},
    GroupingSuggestion{"2+2+2+2+2+2", "Ektaal", "Hindustani"},
    GroupingSuggestion{"2+2+2+2+2+2", "Chautaal (six divisions)", "Hindustani dhrupad"},
    GroupingSuggestion{"9+1+2", "Sankirna Jhampa tala", "Carnatic"},
    GroupingSuggestion{"4+4+2+2", "Chautaal (four claps)", "Hindustani dhrupad"},
    GroupingSuggestion{"2+2+2+3+2+2", "Krivo horo", "Balkan"},
    GroupingSuggestion{"5+2+3+4", "Dhamar", "Hindustani"},
    GroupingSuggestion{"3+4+3+4", "Deepchandi, Jhoomra", "Hindustani"},
    GroupingSuggestion{"2+2+2+2+2+2+2", "Ada chautaal", "Hindustani"},
    GroupingSuggestion{"4+2+4+4", "Dhruva tala", "Carnatic"},
    GroupingSuggestion{"5+5+2+2", "Ata tala", "Carnatic"},
    GroupingSuggestion{"2+2+2+2+3+2+2", "Bučimiš", "Balkan"},
    GroupingSuggestion{"3+4+4+4", "Pancham sawari", "Hindustani"},
    GroupingSuggestion{"3+3+4+2+4", "Son clave 3-2", "Afro-Cuban"},
    GroupingSuggestion{"3+3+4+2+4", "Bo Diddley beat", "Rock and roll"},
    GroupingSuggestion{"3+3+4+2+4", "Kpanlogo cowbell", "Ga"},
    GroupingSuggestion{"3+4+3+2+4", "Rumba clave 3-2", "Afro-Cuban"},
    GroupingSuggestion{"3+3+4+3+3", "Bossa nova", "Brazilian"},
    GroupingSuggestion{"3+3+4+4+2", "Gahu bell", "West African"},
    GroupingSuggestion{"4+4+4+4", "Teentaal", "Hindustani"},
    GroupingSuggestion{"2+2+1+2+1+2+1+2+2+1", "Cáscara high shell 2-3", "Afro-Cuban"},
    GroupingSuggestion{"2+1+2+2+1+2+2+1+2+1", "Cáscara high shell 3-2", "Afro-Cuban"},
    GroupingSuggestion{"3+2+2+2+2+3+2+2", "Yove male mome", "Balkan"},
    GroupingSuggestion{"2+2+2+3+2+2+2+3+2+2", "Sandansko horo", "Balkan"},
};

std::vector<GroupingSuggestion> groupingSuggestions(int pulses)
{
    std::vector<GroupingSuggestion> fits;
    for (const GroupingSuggestion& suggestion : kGroupingSuggestions) {
        if (parseGrouping(suggestion.text)->bar.pulses() == pulses) { fits.push_back(suggestion); }
    }
    return fits;
}

std::string GroupingDraft::keyHint() const
{
    std::string keys = highlighted() < picks.size() ? "Tab fills    " : "";
    if (selection_) { keys += "Enter saves pick    "; }
    else if (valid) {
        keys += "Enter saves    ";
    }
    return keys + "Esc cancels";
}

std::optional<std::size_t> GroupingDraft::pickAt(float y, float row, float separator) const
{
    for (std::size_t i = 0; i < picks.size() && y >= 0.0F; ++i) {
        if (y < picks[i].height(row, 0.0F)) { return i; }
        y -= picks[i].height(row, separator);
    }
    return std::nullopt;
}

void GroupingDraft::moveHighlight(bool up)
{
    const auto count = picks.size();
    if (!count) { return; }
    selection_ = (highlighted() + (up ? count - 1 : 1)) % count;
}

std::string_view GroupingDraft::submission(std::string_view typed) const
{ return selection_ ? std::string_view(picks[*selection_].text) : typed; }

std::string_view GroupingDraft::completion(std::size_t index) const
{
    if (prefix.empty() || index >= picks.size()) { return {}; }
    const std::string_view pick = picks[index].text;
    return pick.starts_with(prefix) ? pick.substr(prefix.size()) : std::string_view{};
}

namespace {

std::string syntaxHint(const Parser& parser)
{
    if (parser.input.starts_with(')')) { return "Check the closing parenthesis"; }
    const auto limit = std::to_string(kMaxBarPulses);
    if (parser.input.empty()) { return "Use at most " + limit + " pulses"; }
    if (parser.spelling.empty() || parser.spelling.ends_with('+') ||
        parser.spelling.ends_with('*') || parser.spelling.ends_with('(')) {
        return "Expected a number from 1 to " + limit + " or (";
    }
    return "Check the numbers and the + or * between them";
}

std::string nextHint(const GroupingDraft& draft, const Tail& tail)
{
    const int left = draft.remaining;
    if (left < 0) { return std::to_string(-left) + " over"; }
    if (!left) { return tail.missing ? "Remove the trailing operator" : ""; }
    if (left < tail.weight) { return "Reduce the multiplier to fit the bar"; }
    if (tail.weight > 1) { return "Each pulse here counts ×" + std::to_string(tail.weight); }
    if (!tail.close.empty()) { return "Close with " + tail.close + " or continue inside"; }
    if (!tail.missing || draft.prefix.empty()) { return {}; }
    return left == 1 ? "Type 1 to finish" : "Next group · 1–" + std::to_string(left) + " or (";
}

void addSuggestions(GroupingDraft& draft, const Tail& tail, int pulses)
{
    const auto& prefix = draft.prefix;
    const auto named = groupingSuggestions(pulses);
    auto offer = [&](std::string pick) {
        if (pick == prefix || std::any_of(draft.picks.begin(), draft.picks.end(),
                                          [&](const auto& p) { return p.text == pick; })) {
            return;
        }
        GroupingPick option{std::move(pick), {}};
        for (const auto& [text, names, origin] : named) {
            if (option.text == text) {
                option.origins.push_back(std::string(origin) + " · " + names);
            }
        }
        if (option.origins.empty()) {
            const auto candidate = parseGrouping(option.text);
            if (!candidate || candidate->bar.pulses() != pulses) { return; }
        }
        draft.picks.push_back(std::move(option));
    };

    for (const auto& choice : named) {
        if (draft.preview || std::string_view(choice.text).starts_with(prefix)) {
            offer(choice.text);
        }
    }
    if (draft.preview && (!prefix.empty() || !draft.picks.empty())) { return; }

    const int left = draft.remaining;
    if (left < 0) {
        const auto last = prefix.find_last_of("0123456789");
        const auto start = prefix.find_last_not_of("0123456789", last) + 1;
        for (int n = 1; n <= pulses; ++n) {
            offer(prefix.substr(0, start) + std::to_string(n) + prefix.substr(last + 1) +
                  tail.close);
        }
    }
    else if (!left) {
        offer((tail.missing ? prefix.substr(0, prefix.size() - 1) : prefix) + tail.close);
    }
    else {
        const int weight = tail.weight;
        const int size = left / weight;
        const std::string before = prefix + (tail.missing ? "" : "+");
        const std::string after =
            tail.close + (left % weight ? "+" + std::to_string(left % weight) : "");
        if (size > 0) {
            offer(before + std::to_string(size) + after);
            for (const int first : {(size + 1) / 2, size / 2, 2, 3}) {
                if (first < 1 || first >= size) { continue; }
                std::string pair = std::to_string(first) + "+" + std::to_string(size - first);
                if (prefix.ends_with('*')) { pair = "(" + pair + ")"; }
                offer(before + pair + after);
            }
        }
        if (!tail.missing && !tail.close.empty()) {
            offer(prefix + tail.close + "+" + std::to_string(left));
        }
    }
}

}  // namespace

GroupingDraft suggestGrouping(std::string_view text, int pulses)
{
    GroupingDraft draft;
    if (text.size() > kMaxGroupingBytes) {
        draft.hint = "Shorten the grouping to " + std::to_string(kMaxGroupingBytes) + " bytes";
        return draft;
    }
    Tail tail;
    Parser parser{text, draft.prefix, &tail};
    Expression entered;
    if (!parser.sum(entered, 0) || !parser.input.empty()) {
        draft.hint = syntaxHint(parser);
        return draft;
    }
    draft.remaining = pulses - entered.pulses;
    for (const int n : entered.nodes) {
        if (n > 0) { draft.groups.push_back(n); }
    }
    draft.valid = draft.prefix.empty() || (!tail.missing && tail.close.empty());
    if (draft.valid && (draft.prefix.empty() || draft.remaining == 0)) {
        draft.preview = parseGrouping(text);
    }
    draft.hint = nextHint(draft, tail);
    addSuggestions(draft, tail, pulses);
    return draft;
}

GroupingDraft draftGrouping(std::string_view text,
                            std::string_view saved,
                            int pulses,
                            std::string barlow)
{
    GroupingDraft draft = suggestGrouping(text, pulses);
    if (!text.empty() || !saved.empty()) {
        draft.picks.insert(draft.picks.begin(), GroupingPick{"", {std::move(barlow)}});
    }
    return draft;
}

}  // namespace groover
