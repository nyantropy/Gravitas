#include "EditHistory.h"

#include <algorithm>
#include <utility>

#include "AssetBrowserSession.h"
#include "ParticleEditorSession.h"
#include "CompositionDocument.h"
#include "DialogueEditorSession.h"

namespace gts::tools
{
    template <class Edit> void EditHistory<Edit>::record(Edit edit, bool changesDocument)
    {
        entries.erase(entries.begin() + cursor, entries.end());
        if (entries.size() == 128)
            entries.erase(entries.begin());

        const auto next = changesDocument ? nextRevision++ : revision;
        entries.push_back({std::move(edit), revision, next});
        cursor   = entries.size();
        revision = next;
    }

    template <class Edit> const Edit* EditHistory<Edit>::pending(bool redo) const
    {
        if (redo ? cursor == entries.size() : cursor == 0)
            return nullptr;
        return &entries[redo ? cursor : cursor - 1].edit;
    }

    template <class Edit> Edit& EditHistory<Edit>::advance(bool redo)
    {
        auto& entry = entries[redo ? cursor : cursor - 1];
        revision    = redo ? entry.after : entry.before;
        cursor      = redo ? cursor + 1 : cursor - 1;
        return entry.edit;
    }

    template <class Edit> void EditHistory<Edit>::discard(bool redo)
    {
        if (!redo)
            --cursor;
        entries.erase(entries.begin() + cursor);
    }

    template <class Edit> void EditHistory<Edit>::forgetTransient()
    {
        const auto transient = [](const Entry& entry)
        {
            return entry.before == entry.after;
        };
        cursor -= std::count_if(entries.begin(), entries.begin() + cursor, transient);
        std::erase_if(entries, transient);
    }

    template <class Edit> void EditHistory<Edit>::markSaved()
    {
        savedRevision = revision;
    }

    template <class Edit> bool EditHistory<Edit>::dirty() const
    {
        return revision != savedRevision;
    }

    template class EditHistory<DialogueDraft::Snapshot>;
    template class EditHistory<CompositionEdit>;
    template class EditHistory<AssetDocument::Edit>;
    template class EditHistory<ParticleEditorSession::Snapshot>;
} // namespace gts::tools
