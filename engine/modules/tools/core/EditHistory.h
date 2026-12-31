#pragma once

#include <cstddef>
#include <vector>

namespace gts::tools
{
    template <class Edit> class EditHistory
    {
        public:
        void        record(Edit edit, bool changesDocument = true);
        const Edit* pending(bool redo) const;
        // Move only after the owner has successfully applied the edit.
        // For a nonthrowing swap, exchange the returned snapshot with the current document.
        Edit& advance(bool redo);
        void  discard(bool redo);
        void  forgetTransient();
        void  markSaved();
        bool  dirty() const;

        private:
        struct Entry
        {
            Edit        edit;
            std::size_t before;
            std::size_t after;
        };
        std::vector<Entry> entries;
        std::size_t        cursor        = 0;
        std::size_t        revision      = 0;
        std::size_t        savedRevision = 0;
        std::size_t        nextRevision  = 1;
    };
} // namespace gts::tools
