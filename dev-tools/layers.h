// Copyright (c) 2026 Francesco Settembrini

#pragma once

#include <QString>

#include <Inventor/nodes/SoSwitch.h>
#include <Inventor/nodes/SoSeparator.h>

#include "shapes.h"


namespace maas {

    class TLayer
    {
        public:
            TLayer(QString strName, SoSeparator* pParent);
            ~TLayer();

            TLayer(const TLayer&) = delete;
            TLayer& operator=(const TLayer&) = delete;

        public:
            void Show(bool bShow);
            SoSeparator* GetRoot();
            QString GetName() { return m_strName; }

            void Add(TShape* pShape);
            void Remove(TShape* pShape);

            void Clear();

            const TVecPtrShapes& GetShapes() const { return m_VecPtrShapes; }

        private:
            QString m_strName;
            SoSwitch* m_pSwitch;
            SoSeparator* m_pParentRoot, * m_pBaseRoot, * m_pRoot;

            TVecPtrShapes m_VecPtrShapes;
    };
} // namespace maas
