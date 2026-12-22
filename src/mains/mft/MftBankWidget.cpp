#include "MftSatelliteWidget.hpp"

#include "../../comp/Port.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;

namespace {

struct MftBankWidget : MftSatelliteWidget {
    explicit MftBankWidget(MftBank* module) : MftSatelliteWidget("MFTBank", module)
    {
        constexpr int kRows = Mft::kPositions / 2;
        for (int row = 0; row < kRows; ++row) {
            const float y = kJackyStart + kJackySpace * static_cast<float>(row);
            addOutput(createOutputCentered<comp::Port>(Vec(1 * kHp, y), module, row));
            addOutput(createOutputCentered<comp::Port>(Vec(3 * kHp, y), module, kRows + row));
        }
    }
};

}  // namespace

Model* modelMftBank = createModel<MftBank, MftBankWidget>("MFTBank");
