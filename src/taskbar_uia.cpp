#include "taskbar_uia.hpp"
#include <initguid.h>
#include <uiautomation.h>

namespace aqb {

int settlePosition(int from, int to, int64_t elapsedMs) {
    double t = std::clamp(double(elapsedMs) / SettleDurationMs, 0.0, 1.0);
    double eased = 1.0 - std::pow(1.0 - t, 3.0);
    return int(std::lround(from + (double(to) - from) * eased));
}

std::optional<int> freeTaskbarX(RECT lane, int width, int desired, const std::vector<RECT> &occupied, int gap) {
    if (width <= 0 || lane.bottom <= lane.top || lane.right - lane.left < width) return {};
    std::vector<std::pair<int, int>> blocked;
    for (auto &r : occupied) {
        if (r.bottom > lane.top && r.top < lane.bottom && r.right > r.left)
            blocked.emplace_back(std::max<int>(lane.left, r.left - gap), std::min<int>(lane.right, r.right + gap));
    }
    std::sort(blocked.begin(), blocked.end());
    int left = lane.left;
    std::optional<int> best;
    auto consider = [&](int right) {
        if (right - left < width) return;
        int cand = std::clamp(desired, left, right - width);
        if (!best || std::abs(int64_t(cand) - desired) < std::abs(int64_t(*best) - desired))
            best = cand;
    };
    for (auto &r : blocked) {
        if (r.second <= left || r.first >= lane.right) continue;
        consider(r.first);
        left = std::max(left, r.second);
    }
    consider(lane.right);
    return best;
}

std::vector<std::optional<int>> arrangeTaskbarWidgets(RECT lane, const std::vector<int> &widths,
                                                      const std::vector<int> &desired,
                                                      const std::vector<RECT> &occupied, int gap) {
    std::vector<std::optional<int>> best(widths.size()), current(widths.size());
    if (widths.size() != desired.size()) return best;
    int bestCount = -1;
    int64_t bestDist = 0;
    auto used = occupied;

    std::function<void(size_t, int, int64_t)> search = [&](size_t idx, int count, int64_t dist) {
        if (idx == widths.size()) {
            if (count > bestCount || (count == bestCount && dist < bestDist)) {
                best = current;
                bestCount = count;
                bestDist = dist;
            }
            return;
        }
        if (count + int(widths.size() - idx) < bestCount) return;
        std::vector<int> cands;
        auto add = [&](int target) {
            auto x = freeTaskbarX(lane, widths[idx], target, used, gap);
            if (x && std::find(cands.begin(), cands.end(), *x) == cands.end()) cands.push_back(*x);
        };
        add(desired[idx]);
        add(lane.left);
        add(lane.right);
        for (auto &r : used) {
            add(r.right + gap);
            add(r.left - gap - widths[idx]);
        }
        for (int x : cands) {
            current[idx] = x;
            used.push_back({x, lane.top, x + widths[idx], lane.bottom});
            search(idx + 1, count + 1, dist + std::abs(int64_t(x) - desired[idx]));
            used.pop_back();
        }
        current[idx].reset();
        search(idx + 1, count, dist);
    };
    search(0, 0, 0);
    return best;
}

template <class T>
struct ComPtr {
    T *p = nullptr;
    ~ComPtr() { if (p) p->Release(); }
    T *operator->() const { return p; }
};

TaskbarSpace readTaskbarSpace(const MonitorInfoEx &monitor, std::atomic<bool> &stop) {
    TaskbarSpace space;
    space.monitor = monitor.handle;
    space.host = taskbarWindowForMonitor(monitor.handle);
    if (stop || !space.host || !GetWindowRect(space.host, &space.bounds)) return space;

    EnumChildWindows(space.host, [](HWND child, LPARAM lp) -> BOOL {
        auto &s = *reinterpret_cast<TaskbarSpace *>(lp);
        wchar_t cls[128]{};
        GetClassNameW(child, cls, 128);
        if (IsWindowVisible(child) && (std::wstring(cls) == L"TrayNotifyWnd" ||
                                       std::wstring(cls) == L"Start" || std::wstring(cls) == L"Button")) {
            RECT r{}, clipped{};
            if (GetWindowRect(child, &r) && IntersectRect(&clipped, &r, &s.bounds))
                s.occupied.push_back(clipped);
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&space));

    ComPtr<IUIAutomation2> uia;
    if (FAILED(CoCreateInstance(CLSID_CUIAutomation8, nullptr, CLSCTX_INPROC_SERVER,
                                IID_IUIAutomation2, reinterpret_cast<void **>(&uia.p))))
        return space;
    uia->put_ConnectionTimeout(1000);
    uia->put_TransactionTimeout(1500);

    ComPtr<IUIAutomationElement> root;
    ComPtr<IUIAutomationCondition> cond;
    ComPtr<IUIAutomationCacheRequest> cache;
    ComPtr<IUIAutomationElementArray> elems;
    VARIANT vt{};
    vt.vt = VT_BOOL;
    vt.boolVal = VARIANT_TRUE;
    if (FAILED(uia->ElementFromHandle(space.host, &root.p)) ||
        FAILED(uia->CreatePropertyCondition(UIA_IsControlElementPropertyId, vt, &cond.p)) ||
        FAILED(uia->CreateCacheRequest(&cache.p)))
        return space;

    for (auto id : {UIA_ControlTypePropertyId, UIA_BoundingRectanglePropertyId, UIA_IsOffscreenPropertyId,
                    UIA_ProcessIdPropertyId, UIA_IsKeyboardFocusablePropertyId}) {
        if (FAILED(cache->AddProperty(id))) return space;
    }
    if (stop || FAILED(root->FindAllBuildCache(TreeScope_Descendants, cond.p, cache.p, &elems.p)) || !elems.p)
        return space;

    int len = 0;
    elems->get_Length(&len);
    for (int i = 0; i < len && !stop; ++i) {
        ComPtr<IUIAutomationElement> item;
        if (FAILED(elems->GetElement(i, &item.p))) continue;
        int type = 0, pid = 0;
        BOOL offscreen = TRUE, focusable = FALSE;
        RECT r{}, clipped{};
        if (FAILED(item->get_CachedProcessId(&pid)) || pid == int(GetCurrentProcessId()) ||
            FAILED(item->get_CachedIsOffscreen(&offscreen)) || offscreen ||
            FAILED(item->get_CachedControlType(&type)) ||
            FAILED(item->get_CachedBoundingRectangle(&r)))
            continue;
        item->get_CachedIsKeyboardFocusable(&focusable);
        bool isBtn = type == UIA_ButtonControlTypeId || type == UIA_CheckBoxControlTypeId ||
                     type == UIA_RadioButtonControlTypeId || type == UIA_ListItemControlTypeId ||
                     type == UIA_MenuItemControlTypeId || type == UIA_SplitButtonControlTypeId;
        if ((isBtn || focusable) && IntersectRect(&clipped, &r, &space.bounds) &&
            clipped.right - clipped.left < space.bounds.right - space.bounds.left) {
            space.occupied.push_back(clipped);
        }
    }
    return space;
}

} // namespace aqb
