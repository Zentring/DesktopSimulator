#pragma once

namespace simulator {

enum class PrerequisiteStatus {
    Satisfied,
    RemoteDesktopDisabled,
    ChildSessionsDisabled,
    CheckFailed,
};

PrerequisiteStatus CheckPrerequisites();

}  // namespace simulator
