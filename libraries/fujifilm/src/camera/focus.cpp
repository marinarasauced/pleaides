
#include "fujifilm/camera/focus.hpp"
#include "fujifilm/camera/properties.hpp"
#include "fujifilm/error.hpp"


namespace fujifilm::camera {

    void Focus::set_mode(long mode)
    {
        camera_.properties().set(XT5_API_CODE_SetFocusMode, XT5_API_PARAM_SetFocusMode, mode);
    }

    long Focus::mode() const
    {
        long mode = 0;
        camera_.properties().get(XT5_API_CODE_GetFocusMode, XT5_API_PARAM_GetFocusMode, &mode);
        return mode;
    }


    Focus::Range Focus::range() const
    {
        XT5_FOCUS_POS_CAP cap{};
        cap.lSizeFocusPosCap = sizeof(cap);
        cap.lStructVer = 0x00010000;
        long cap_size = sizeof(cap);
        camera_.properties().cap(XT5_API_CODE_CapFocusPos, XT5_API_PARAM_CapFocusPos, &cap_size, &cap);
        return Range{
            .infinity = cap.lFocusPlsINF,
            .min_distance = cap.lFocusPlsMOD,
            .oversearch_infinity = cap.lFocusOverSearchPlsINF,
            .oversearch_min_distance = cap.lFocusOverSearchPlsMOD,
            .dof_cap = cap.lFocusPlsFCSDepthCap,
            .min_step = cap.lMinDriveStepMFDriveEndThresh,
        };
    }

    long Focus::position() const
    {
        long position = 0;
        camera_.properties().get(XT5_API_CODE_GetFocusPos, XT5_API_PARAM_GetFocusPos, &position);
        return position;
    }

    void Focus::move_to_position(long position)
    {
        camera_.properties().set(XT5_API_CODE_SetFocusPos, XT5_API_PARAM_SetFocusPos, position);
    }

    void Focus::move_to_infinity()
    {
        const auto r = range();
        if (!r.valid()) {
            throw Error("lens does not report a valid focus range");
        }
        move_to_position(r.infinity);
    }

} // namespace fujifilm::camera
