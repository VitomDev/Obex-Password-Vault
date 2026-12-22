#pragma once

#include "app/panel.h"
#include "core/vault.h"

#include <functional>
#include <set>
#include <vector>

namespace obex {

// The vault: search and list on the left, the chosen entry on the right,
// shown read-only with copy buttons or edited in place.
class VaultPanel : public Panel {
public:
    // Saves the vault after a change; false if it could not be written.
    std::function<bool()> onChanged;
    std::function<void(const std::wstring& text, bool secret)> onCopy;
    std::function<std::wstring()> onGenerate;
    std::function<void()> onImport;

    void SetEntries(std::vector<Entry>* entries);
    // Forgets everything shown, before the vault is locked.
    void Reset();
    void FocusSearch();
    void Reload();
    // Selects this entry, e.g. one just added.
    void SelectEntry(uint64_t id);
    // Shown under the selected entry until another one is selected.
    void SetError(std::wstring error);
    // After any save that worked: whatever failed before is in the file now.
    void Saved() {
        error_.clear();
        unsaved_.clear();
    }
    // Entries edited here whose save failed: the change is only in memory.
    const std::set<uint64_t>& unsaved() const { return unsaved_; }
    bool IsEditing() const { return editing_; }

    void OnDefault() override;
    void OnEscape() override;

private:
    void CreateControls() override;
    void Layout() override;
    void OnCommand(int id, int code) override;
    bool OnDrawItem(const DRAWITEMSTRUCT& item) override;
    void OnPaint(HDC dc) override;
    LRESULT OnMessage(UINT message, WPARAM wParam, LPARAM lParam, bool& handled) override;

    void Filter();
    void Select(uint64_t entry);
    void ShowEntry();
    void StartEdit(bool isNew);
    void Generate();
    void SaveEdit();
    void CancelEdit();
    void Delete();
    void Copy(int field, int button);
    void OpenUrl();
    void SetEditing(bool editing);
    Entry* Current();

    std::vector<Entry>* entries_ = nullptr;
    std::vector<int> visible_;  // Positions in entries_, renewed by Filter()
    uint64_t selected_ = 0;     // Id of the entry shown or edited; 0 is none
    bool editing_ = false;
    bool isNew_ = false;
    bool reveal_ = false;
    std::set<uint64_t> unsaved_;
    std::wstring error_;
    int divider_ = 0;
};

}  // namespace obex
