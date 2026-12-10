#ifndef CLEVELMETER_H
#define CLEVELMETER_H

#include <QWidget>

// Vumètre horizontal (dBFS) avec un repère de seuil réglable à la souris.
class CLevelMeter : public QWidget {
    Q_OBJECT
public:
    explicit CLevelMeter(QWidget *parent = nullptr);

    void setLevel(double dB);
    void setThreshold(int dB);
    int threshold(void) const;
    void reset(void);

    QSize sizeHint(void) const override;
    QSize minimumSizeHint(void) const override;
signals:
    void thresholdChanged(int dB);
protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
private:
    double level;
    int thresholdDB;

    QRectF trackRect(void) const;
    double dBToX(double dB) const;
    void setThresholdFromX(double x);
};

#endif // CLEVELMETER_H
