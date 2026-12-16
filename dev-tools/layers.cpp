// Copyright (c) 2026 Francesco Settembrini

#include "layers.h"

namespace maas {

    TLayer::TLayer(QString strName, SoSeparator* pParentRoot)
    {
        assert(pParentRoot);

        m_strName = strName;
        m_pParentRoot = pParentRoot;

        m_pBaseRoot = new SoSeparator;
        assert(m_pBaseRoot);
        m_pBaseRoot->ref();
        m_pParentRoot->addChild(m_pBaseRoot);

        m_pSwitch = new SoSwitch;
        assert(m_pSwitch);
        m_pBaseRoot->addChild(m_pSwitch);
        m_pSwitch->whichChild = SO_SWITCH_ALL;

        m_pRoot = new SoSeparator;
        assert(m_pRoot);
        m_pSwitch->addChild(m_pRoot);
    }

    TLayer::~TLayer()
    {
        Clear();

        if (m_pParentRoot && m_pBaseRoot)
        {
            m_pParentRoot->removeChild(m_pBaseRoot);
        }

        if (m_pBaseRoot)
        {
            m_pBaseRoot->unref();
        }
    }

    //void TLayer::Clear()
    //{
    //    for (auto pObj : m_VecPtrShapes)
    //    {
    //        delete pObj;
    //        pObj = nullptr;
    //    }

    //    m_VecPtrShapes.clear();
    //}

    void TLayer::Clear()
    {
        for (auto pObj : m_VecPtrShapes)
        {
            if (pObj != nullptr)
            {
                pObj->SetBlinking(false); // Ferma eventuali sensori Coin3D prima di distruggere il nodo!
                delete pObj;
                pObj = nullptr;
            }
        }

        m_VecPtrShapes.clear();
    }

    void TLayer::Add(TShape* pShape)
    {
        if (pShape)
        {
            m_VecPtrShapes.push_back(pShape);
        }
    }

    void TLayer::Remove(TShape* pShape)
    {
        if (!pShape) return;

        auto it = std::find(m_VecPtrShapes.begin(), m_VecPtrShapes.end(), pShape);
        if (it != m_VecPtrShapes.end())
        {
            delete* it;                 // Distrugge TShape (che si stacca da Coin3D)
            m_VecPtrShapes.erase(it);   // Rimuove la cella dal vettore compattando i successivi
        }
    }

    void TLayer::Show(bool bShow)
    {
        assert(m_pSwitch);

        m_pSwitch->whichChild = bShow ? SO_SWITCH_ALL : SO_SWITCH_NONE;
    }

    SoSeparator* TLayer::GetRoot()
    {
        assert(m_pRoot);

        return m_pRoot;
    }

} // namespace maas
