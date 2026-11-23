#pragma once

#include <QGraphicsRectItem>
#include <QRectF>

// --------------------------------------------------------------------------
// ScreenshotRectItem —— 截图框选模式的临时矩形
//
// 设计原则：**完全解耦**，与项目任何业务逻辑无关。
//  它是 scene 里的"外来者"，WarRoomModel/序列化/撤销栈/自动布局都不认识它。
//  唯一职责：显示一个半透明矩形，让用户拖/调整大小，退出框选模式时 delete。
//
// 能力：
//   1. 鼠标拖内部 → 移动整个矩形（ItemIsMovable）
//   2. 鼠标拖 8 个把手（4角+4边中）→ 调整大小
//   3. Shift + 拖角把手 → 保持宽高比等比缩放
//   4. 光标随悬停位置自动变（十字/双向箭头）
// --------------------------------------------------------------------------
class ScreenshotRectItem : public QGraphicsRectItem
{
public:
	explicit ScreenshotRectItem(QGraphicsItem* parent = nullptr);

	// 矩形初始大小（场景坐标），默认放到视口中心
	static constexpr qreal kDefaultW = 600.0;
	static constexpr qreal kDefaultH = 400.0;
	static constexpr qreal kHandleSize = 12.0;  // 把手半边长（场景坐标）
	static constexpr qreal kMinSize = 20.0;      // 矩形最小宽高

	// 视觉参数（QSS 风格，方便后续调整）
	struct Style {
		QColor fillColor = QColor(255, 200, 50, 40);   // 半透明琥珀色填充
		QColor borderColor = QColor(255, 200, 50);      // 边框
		qreal borderWidth = 2.0;
		QColor handleColor = Qt::white;
		QColor handleBorder = Qt::black;
		qreal handleBorderWidth = 1.0;
	};

	// QGraphicsRectItem overrides
	QRectF boundingRect() const override;
	void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
		QWidget* widget = nullptr) override;
	int type() const override { return UserType + 1001; }

protected:
	void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
	void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
	void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
	void hoverMoveEvent(QGraphicsSceneHoverEvent* event) override;

private:
	// 8 个把手的位置枚举（角 + 边中点）
	enum Handle {
		None = 0,
		TopLeft, Top, TopRight,
		Left,           Right,
		BottomLeft, Bottom, BottomRight
	};

	// 根据场景坐标点，判断落在哪个把手或矩形内部
	Handle hitTest(const QPointF& scenePos) const;

	// 矩形当前 rect 取/设（带 min size 钳位）
	void setRectClamped(const QRectF& r);

	// 画单个把手
	void drawHandle(QPainter* painter, const QPointF& center) const;

	// 当前操作状态
	Handle m_activeHandle = None;     // 鼠标按下时命中的把手
	QPointF m_pressRectTopLeft;       // 按下时矩形的左上
	QPointF m_pressRectBottomRight;   // 按下时矩形的右下
	QPointF m_pressMouseScene;        // 按下时鼠标场景坐标
	bool m_shiftPressed = false;      // 当前是否按住 Shift（等比缩放）
};
