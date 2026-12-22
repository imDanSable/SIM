#include "MftSatelliteWidget.hpp"

#include "../../comp/Port.hpp"

using ::sim_widget::kHp;
using ::sim_widget::kJackySpace;
using ::sim_widget::kJackyStart;

namespace {

struct MftPolyWidget : MftSatelliteWidget {
    explicit MftPolyWidget(MftPoly* module) : MftSatelliteWidget("MFTPoly", module)
    {
        for (int row = 0; row < Mft::kBanks; ++row) {
            const float y = kJackyStart + kJackySpace * static_cast<float>(row);
            addOutput(createOutputCentered<comp::Port>(Vec(2 * kHp, y), module, row));
        }
    }
};

}  // namespace

Model* modelMftPoly = createModel<MftPoly, MftPolyWidget>("MFTPoly");
