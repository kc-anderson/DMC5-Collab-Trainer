#include <string>
#include <spdlog/spdlog.h>

#include "D3D11Hook.hpp"

#include "ModFramework.hpp"

using namespace std;

bool D3D11Hook::m_execute_present_detour{ true };
bool D3D11Hook::m_execute_resize_buffer_detour{ true };

static D3D11Hook* g_d3d11_hook = nullptr;

D3D11Hook::~D3D11Hook() {
    unhook();
}

bool D3D11Hook::hook() {
    spdlog::info("Hooking D3D11");

    g_d3d11_hook = this;

    HWND h_wnd = GetDesktopWindow();
    IDXGISwapChain* swap_chain = nullptr;
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;

    D3D_FEATURE_LEVEL feature_level = D3D_FEATURE_LEVEL_11_0;
    DXGI_SWAP_CHAIN_DESC swap_chain_desc;

    ZeroMemory(&swap_chain_desc, sizeof(swap_chain_desc));

    swap_chain_desc.BufferCount = 1;
    swap_chain_desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swap_chain_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swap_chain_desc.OutputWindow = h_wnd;
    swap_chain_desc.SampleDesc.Count = 1;
    swap_chain_desc.Windowed = TRUE;
    swap_chain_desc.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
    swap_chain_desc.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
    swap_chain_desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_NULL, nullptr, 0, &feature_level, 1, D3D11_SDK_VERSION, &swap_chain_desc, &swap_chain, &device, nullptr, &context))) {
        spdlog::error("Failed to create D3D11 device");
        return false;
    }

    auto present_fn = (*(uintptr_t**)swap_chain)[8];
    auto resize_buffers_fn = (*(uintptr_t**)swap_chain)[13];

    // TU8 port: newer REFramework builds hook DXGI by replacing the swap chain vtable entries, so the
    // "Present" read from a dummy swap chain can be REFramework's own detour. Inline-hooking that breaks
    // REFramework's re-hooking and ends in "present failed / parameter is incorrect". Refuse instead.
    auto owner_of = [](uintptr_t addr) -> std::string {
        HMODULE mod{};
        char path[MAX_PATH]{};
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)addr, &mod) &&
            GetModuleFileNameA(mod, path, MAX_PATH)) {
            std::string s{ path };
            auto slash = s.find_last_of("\\/");
            s = slash == std::string::npos ? s : s.substr(slash + 1);
            for (auto& c : s) c = (char)tolower((unsigned char)c);
            return s;
        }
        return "?";
    };
    const auto present_owner = owner_of(present_fn);
    const auto resize_owner = owner_of(resize_buffers_fn);
    spdlog::info("[D3D11] Present {:x} ({}), ResizeBuffers {:x} ({})", present_fn, present_owner, resize_buffers_fn, resize_owner);
    if (present_owner != "dxgi.dll" || resize_owner != "dxgi.dll") {
        spdlog::error("[D3D11] DXGI is already hooked by another module; not hooking D3D11 (switch the game to DirectX 12 to use the trainer with this REFramework).");
        device->Release();
        context->Release();
        swap_chain->Release();
        m_hooked = false;
        return false;
    }

    m_present_hook = std::make_unique<FunctionHook>(present_fn, (uintptr_t)&D3D11Hook::present);
    m_resize_buffers_hook = std::make_unique<FunctionHook>(resize_buffers_fn, (uintptr_t)&D3D11Hook::resize_buffers);

    device->Release();
    context->Release();
    swap_chain->Release();

    m_hooked = m_present_hook->create() && m_resize_buffers_hook->create();

    return m_hooked;
}

bool D3D11Hook::unhook() {
	// TU8 port: hook() refuses to hook when REFramework already owns DXGI, leaving these null (crash on DX11 in TU8.3)
	const bool present_ok = !m_present_hook || m_present_hook->remove();
	const bool resize_ok  = !m_resize_buffers_hook || m_resize_buffers_hook->remove();
	if (present_ok && resize_ok) {
		m_hooked = false;
		return true;
	}

    return false;
}

void D3D11Hook::skip_detours(const std::function<void()>& code)
{
    const bool back_present         = m_execute_present_detour;
    const bool back_resize_buffer   = m_execute_resize_buffer_detour;

    m_execute_present_detour        = false;
    m_execute_resize_buffer_detour  = false;

    code();

    m_execute_present_detour        = back_present;
    m_execute_resize_buffer_detour  = back_resize_buffer;
}

thread_local size_t g_d3d11_internal_inside_present = 0;
HRESULT last_d3d11_present_result = S_OK;

HRESULT WINAPI D3D11Hook::present(IDXGISwapChain* swap_chain, UINT sync_interval, UINT flags) {
    std::scoped_lock _{ g_framework->get_hook_monitor_mutex() };

    auto d3d11 = g_d3d11_hook;

    // This line must be called before calling our detour function because we might have to unhook the function inside our detour.
    auto present_fn = d3d11->m_present_hook->get_original<decltype(D3D11Hook::present)>();

    if (m_execute_present_detour && g_d3d11_internal_inside_present == 0) {
        D3D11HOOK_INTERNAL({
            d3d11->m_swap_chain = swap_chain;
            swap_chain->GetDevice(__uuidof(d3d11->m_device), (void**)&d3d11->m_device);

            if (d3d11->m_on_present) {
                d3d11->m_on_present(*d3d11);
            }
        });
    }

    g_d3d11_internal_inside_present++;

    last_d3d11_present_result = present_fn(swap_chain, sync_interval, flags);

    g_d3d11_internal_inside_present--;

    return last_d3d11_present_result;
}

thread_local size_t g_d3d11_internal_inside_resize_buffers = 0;
HRESULT last_d3d11_resize_buffers_result = S_OK;

HRESULT WINAPI D3D11Hook::resize_buffers(IDXGISwapChain* swap_chain, UINT buffer_count, UINT width, UINT height, DXGI_FORMAT new_format, UINT swap_chain_flags) {
    std::scoped_lock _{ g_framework->get_hook_monitor_mutex() };
    
    auto d3d11 = g_d3d11_hook;

    auto resize_buffers_fn = d3d11->m_resize_buffers_hook->get_original<decltype(D3D11Hook::resize_buffers)>();

    if (m_execute_resize_buffer_detour && g_d3d11_internal_inside_resize_buffers == 0) {
        D3D11HOOK_INTERNAL({
            if (d3d11->m_on_resize_buffers) {
                d3d11->m_on_resize_buffers(*d3d11, width, height);
            }
        });
    }

    g_d3d11_internal_inside_resize_buffers++;

    last_d3d11_resize_buffers_result = resize_buffers_fn(swap_chain, buffer_count, width, height, new_format, swap_chain_flags);

    g_d3d11_internal_inside_resize_buffers--;

    return last_d3d11_resize_buffers_result;
}
