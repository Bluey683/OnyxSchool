#include "pch.h"
#include "App.h"

[Platform::MTAThread]
int main(Platform::Array<Platform::String^>^ args) {
    (void)args;
    auto source = ref new OnyxSchoolUWP::App();
    Windows::ApplicationModel::Core::CoreApplication::Run(source);
    return 0;
}
