#pragma once
#include <windows.h>
#include <windows.applicationmodel.core.h>
#include <windows.applicationmodel.activation.h>
#include <windows.ui.core.h>
#include <windows.system.h>
#include <cstdint>

namespace OnyxSchoolUWP {

struct Renderer; // Native C++/D3D11 implementation (kept behind a pointer for C++/CX).

public ref class App sealed : public Windows::ApplicationModel::Core::IFrameworkViewSource {
public:
    virtual Windows::ApplicationModel::Core::IFrameworkView^ CreateView();
};

public ref class GameView sealed : public Windows::ApplicationModel::Core::IFrameworkView {
public:
    GameView();
    virtual void Initialize(Windows::ApplicationModel::Core::CoreApplicationView^ applicationView);
    virtual void SetWindow(Windows::UI::Core::CoreWindow^ window);
    virtual void Load(Platform::String^ entryPoint);
    virtual void Run();
    virtual void Uninitialize();

private:
    Windows::UI::Core::CoreWindow^ m_window;
    Renderer* m_renderer;
    bool m_exit;
    bool m_keys[256];
    float m_cameraX;
    float m_cameraZ;

    void OnActivated(Windows::ApplicationModel::Core::CoreApplicationView^ sender,
                     Windows::ApplicationModel::Activation::IActivatedEventArgs^ args);
    void OnWindowClosed(Windows::UI::Core::CoreWindow^ sender,
                        Windows::UI::Core::CoreWindowEventArgs^ args);
    void OnSizeChanged(Windows::UI::Core::CoreWindow^ sender,
                       Windows::UI::Core::WindowSizeChangedEventArgs^ args);
    void OnKeyDown(Windows::UI::Core::CoreWindow^ sender,
                   Windows::UI::Core::KeyEventArgs^ args);
    void OnKeyUp(Windows::UI::Core::CoreWindow^ sender,
                 Windows::UI::Core::KeyEventArgs^ args);
};

}
