#include "trsh_wrapper.h"
#include "tracshats/trac_struct.hpp"
#include "tracshats/trac_api.hpp"

#include <algorithm>
#include <iostream>

class TrShWrapperPrivate {

public:

    /**
     * @brief Проверка рамки цели (cx/cy -- центр, протокол ГОЭН-220)
     * @details Пока размер кадра неизвестен (до первого кадра), проверяется
     * только геометрия и левая/верхняя граница. Правая/нижняя граница
     * проверяется в initTracker(), когда fr_w0/fr_h0 уже заполнены.
     */
    bool targetRectValid(const TrShWrapper::Rect &r) const
    {
        if (!r.valid())
            return false;

        // cx/cy -- центр рамки, поэтому полуразмер должен помещаться
        // в кадр с каждой стороны (проверяется даже до знания размеров кадра).
        if (r.cx < r.w / 2 || r.cy < r.h / 2)
            return false;
        if (m_t_ctl.fr_w0 > 0 && r.cx > m_t_ctl.fr_w0 - r.w / 2)
            return false;
        if (m_t_ctl.fr_h0 > 0 && r.cy > m_t_ctl.fr_h0 - r.h / 2)
            return false;

        return true;
    }

    void createTracker(const cv::Mat &f)
    {
        if (m_t != nullptr)
            return;

        m_t_ctl.trac_id = 255;
        m_t_ctl.fr_w0 = f.cols;
        m_t_ctl.fr_h0 = f.rows;
        m_t_ctl.img_orig_type = f.type();
        m_t_ctl.new_frame = 1;

        bool ok = false;
        m_t = std::shared_ptr<trac_tmml>(create_track(m_iniFileName.c_str(), ok, m_t_ctl));
        if(!ok) {
            std::cerr << "Could not create tmml trac" << std::endl;
            return;
        }
    }

    void setReinitFrame(int offset = 1)
    {
        m_reinit_frm = m_f_cnt + offset;
    }

    void initTracker()
    {
        // Размер кадра заполняется только в createTracker(), поэтому здесь
        // выполняется финальная проверка цели -- в том числе для цели, заданной
        // до первого кадра, когда проверять границы было ещё нечем.
        if (m_t_ctl.fr_w0 <= 0 || m_t_ctl.fr_h0 <= 0 ||
            !targetRectValid(m_targetObj)) {
            m_reinit_frm = -1;
            m_t_ctl.zahvat = 0;
            m_t_ctl.key = 0;
            m_t_ctl.rect_ok = 0;
            m_t_ctl.ok_match = 0;
            std::cerr << "[TrShWrapper] invalid target — capture not started"
                      << std::endl;
            return;
        }

        float cw = 1.0f / m_t_ctl.fr_w0;
        float ch = 1.0f / m_t_ctl.fr_h0;

        m_t_ctl.obj_xy_x = (m_targetObj.cx) * cw;
        m_t_ctl.obj_xy_y = (m_targetObj.cy) * ch;
        m_t_ctl.obj_wh_2_w = (m_targetObj.w / 2.0f) * cw;
        m_t_ctl.obj_wh_2_h = (m_targetObj.h / 2.0f) * ch;
        m_t_ctl.key = 0;
        m_t_ctl.zahvat = 1;
        m_t_ctl.rect_ok = 2;
    }

    bool track(cv::Mat &f)
    {
        if (!m_t)          // ← трекер не создан (INI не найден) — выходим
            return false;


        m_t_ctl.work_number = m_f_cnt;
        m_t_ctl.img_orig_data = f.data;

        m_t_ctl.roi_l = std::clamp(
            (int)std::round((m_t_ctl.obj_xy_x - m_t_ctl.obj_wh_2_w * m_ext_wh) *
                             f.cols),
            1,
            f.cols - 4);

        m_t_ctl.roi_t = std::clamp(
            (int)std::round((m_t_ctl.obj_xy_y - m_t_ctl.obj_wh_2_h * m_ext_wh) *
                             f.rows),
            1,
            f.rows - 4);

        m_t_ctl.roi_w = std::clamp(
            (int)std::round(m_t_ctl.obj_wh_2_w * 2.0f * m_ext_wh * f.cols),
            2,
            f.cols - m_t_ctl.roi_l - 1);

        m_t_ctl.roi_h = std::clamp(
            (int)std::round(m_t_ctl.obj_wh_2_h * 2.0f * m_ext_wh * f.rows),
            2,
            f.rows - m_t_ctl.roi_t - 1);

        try {

            if (get_trac(m_t) >= 0 && m_t_ctl.ok_match) {

                m_objF.cx = m_t_ctl.obj_xy_x;
                m_objF.cy = m_t_ctl.obj_xy_y;
                m_objF.w = m_t_ctl.obj_wh_2_w * 2.0f;
                m_objF.h = m_t_ctl.obj_wh_2_h * 2.0f;

                m_obj.cx = (int)std::round(m_objF.cx * f.cols);
                m_obj.cy = (int)std::round(m_objF.cy * f.rows);
                m_obj.w = (int)std::round(m_objF.w * f.cols);
                m_obj.h = (int)std::round(m_objF.h * f.rows);

                m_roi.w = m_t_ctl.roi_w;
                m_roi.h = m_t_ctl.roi_h;
                m_roi.cx = m_t_ctl.roi_l + m_roi.w / 2;
                m_roi.cy = m_t_ctl.roi_t + m_roi.h / 2;

                return true;
            }

        } catch (const cv::Exception &e) {

            std::cerr << "OpenCV exception: " << e.what() << std::endl;
        }

        return false;
    }

    bool update(cv::Mat &frame)
    {
        // Каждый кадр начинается с "пустого" результата. Рамки заполняются
        // только при успешном совпадении в track(), поэтому любой потребитель
        // после trackFrame() получает либо свежий результат, либо нули -- а не
        // старую рамку от предыдущего удачного кадра.
        m_obj = {};
        m_roi = {};
        m_objF = {};
        m_t_ctl.ok_match = 0;

        if (m_f_cnt == 0)
            createTracker(frame);

        if (m_reinit_frm == m_f_cnt)
            initTracker();

        bool res = false;

        if (m_t_ctl.zahvat)
            res = track(frame);


        m_f_cnt++;
        return res;
    }


public:
    std::string m_iniFileName;

    trac_struct m_t_ctl;
    float m_ext_wh = 8; //2.f * m_ext_wh_2;
    std::shared_ptr<trac_tmml> m_t = nullptr;

    long long m_f_cnt = 0;
    long long m_reinit_frm = -1;

    TrShWrapper::Rect m_targetObj;

    TrShWrapper::Rect m_obj;
    TrShWrapper::RectF m_objF;
    TrShWrapper::Rect m_roi;


};

//--------------------------------------------------

TrShWrapper::TrShWrapper()
    : m_d {new TrShWrapperPrivate()}
{
}

TrShWrapper::~TrShWrapper()
{

    delete m_d;
}

void TrShWrapper::setIniFileNamePath(const std::string &fileNamePath)
{
    m_d->m_iniFileName = fileNamePath;
}

float TrShWrapper::roiExt() const
{
    return m_d->m_ext_wh;
}

void TrShWrapper::setRoiExt(float ext)
{
    m_d->m_ext_wh = ext;
}

void TrShWrapper::reset()
{
    m_d->m_t.reset();
    m_d->m_f_cnt = 0;
    m_d->m_reinit_frm = -1;
    m_d->m_targetObj = {};
    m_d->m_obj = {};
    m_d->m_roi = {};
    m_d->m_objF = {};

    // Сбрасываем состояние захвата: без этого после пересоздания трекера
    // active() вернул бы true ещё до того, как задана новая цель.
    m_d->m_t_ctl.key = 0;
    m_d->m_t_ctl.zahvat = 0;
    m_d->m_t_ctl.rect_ok = 0;
    m_d->m_t_ctl.ok_match = 0;
    // Размеры старого кадра больше не актуальны -- цель, заданная до первого
    // кадра после reset(), будет проверена в initTracker() по новым размерам.
    m_d->m_t_ctl.fr_w0 = 0;
    m_d->m_t_ctl.fr_h0 = 0;

    std::cerr << "[TrShWrapper] reset() — tracker destroyed" << std::endl;
}

bool TrShWrapper::isValid() const {
    return m_d->m_t != nullptr;
}

void TrShWrapper::setTargetObject(const Rect &objectRect)
{
    stopTracking();

    // cx/cy — центр рамки (по протоколу ГОЭН-220), проверяем по полуразмерам.
    if (!m_d->targetRectValid(objectRect))
        return;

    // Размер кадра неизвестен до создания трекера: сохраняем цель и применяем
    // её на первом же кадре (в initTracker(), после createTracker()).
    const bool frameSizeKnown =
        (m_d->m_t_ctl.fr_w0 > 0 && m_d->m_t_ctl.fr_h0 > 0);

    // Не показывать старую цель/ROI, пока трекер не захватит новую.
    m_d->m_obj = {};
    m_d->m_roi = {};
    m_d->m_objF = {};
    m_d->m_t_ctl.ok_match = 0;

    m_d->m_targetObj = objectRect;

    // Если трекер уже работает, один кадр уходит на остановку (key == 27).
    m_d->setReinitFrame(frameSizeKnown ? 1 : 0);
}

void TrShWrapper::stopTracking()
{
    m_d->m_t_ctl.key = 27;
}

bool TrShWrapper::trackFrame(cv::Mat &frame)
{
    return m_d->update(frame);
}

bool TrShWrapper::active() const
{
    return m_d->m_t != nullptr && m_d->m_t_ctl.zahvat;
}

bool TrShWrapper::lockedOn() const
{
    return m_d->m_t != nullptr && m_d->m_t_ctl.ok_match;
}

const TrShWrapper::Rect &TrShWrapper::roiRect() const
{
    return m_d->m_roi;
}

const TrShWrapper::Rect &TrShWrapper::objectRect() const
{
    return m_d->m_obj;
}

const TrShWrapper::RectF &TrShWrapper::objectRectF() const
{
    return m_d->m_objF;
}

long long TrShWrapper::frameCounter() const
{
    return m_d->m_f_cnt;
}

void *TrShWrapper::tctl()
{
    return &m_d->m_t_ctl;
}
