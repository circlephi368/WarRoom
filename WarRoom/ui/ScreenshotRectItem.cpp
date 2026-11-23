#include "ScreenshotRectItem.h"

#include <QPainter>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneHoverEvent>
#include <QCursor>
#include <Qt>

static const ScreenshotRectItem::Style kStyle;  // 一个静态样式实例

// --------------------------------------------------------------------------
ScreenshotRectItem::ScreenshotRectItem(QGraphicsItem* parent)
	: QGraphicsRectItem(parent)
{
	// 初始 rect：先用默认值，框选模式开启时再放到视口中心
	setRect(-kDefaultW / 2, -kDefaultH / 2, kDefaultW, kDefaultH);

	// 关键 flags：
	//   ItemIsSelectable  → 才能被选中
	//   ItemIsMovable     → 拖内部时自动移动
	// 注意：**不要**设 ItemSendsGeometryChanges / ItemIsFocusable——
	// 我们完全不想让它影响其他 item 或接收键盘焦点
	setFlags(ItemIsSelectable | ItemIsMovable);
	setAcceptHoverEvents(true);
	setZValue(9999);   // 置顶，避免被任何真实节点/连线遮挡
	setBrush(QBrush(kStyle.fillColor));
	setPen(QPen(kStyle.borderColor, kStyle.borderWidth));
	setFlag(ItemIsMovable, false);  // 暂时关闭，等框选模式激活时再开
}

// --------------------------------------------------------------------------
QRectF ScreenshotRectItem::boundingRect() const
{
	// 把手在矩形外面 kHandleSize，所以 boundingRect 要扩一圈
	QRectF r = rect();
	const qreal pad = kHandleSize + 2.0;
	r.adjust(-pad, -pad, pad, pad);
	return r;
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::paint(QPainter* painter,
	const QStyleOptionGraphicsItem* /*option*/, QWidget* /*widget*/)
{
	// 画填充 + 边框（基类 drawRect 会用 setBrush/setPen 自动处理）
	QRectF r = rect();

	painter->setPen(QPen(kStyle.borderColor, kStyle.borderWidth, Qt::SolidLine,
		Qt::SquareCap, Qt::MiterJoin));
	painter->setBrush(QBrush(kStyle.fillColor));
	painter->drawRect(r);

	// 选中态才画把手——不选中时不干扰视线
	if (isSelected()) {
		// 角
		drawHandle(painter, r.topLeft());
		drawHandle(painter, r.topRight());
		drawHandle(painter, r.bottomLeft());
		drawHandle(painter, r.bottomRight());
		// 边中点
		drawHandle(painter, QPointF(r.center().x(), r.top()));
		drawHandle(painter, QPointF(r.center().x(), r.bottom()));
		drawHandle(painter, QPointF(r.left(), r.center().y()));
		drawHandle(painter, QPointF(r.right(), r.center().y()));
	}
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::drawHandle(QPainter* painter, const QPointF& center) const
{
	QRectF handle(center.x() - kHandleSize, center.y() - kHandleSize,
		kHandleSize * 2, kHandleSize * 2);
	painter->setPen(QPen(kStyle.handleBorder, kStyle.handleBorderWidth));
	painter->setBrush(QBrush(kStyle.handleColor));
	painter->drawRect(handle);
}

// --------------------------------------------------------------------------
ScreenshotRectItem::Handle ScreenshotRectItem::hitTest(const QPointF& scenePos) const
{
	QRectF r = rect();

	// ============ 判定策略（与真实节点边框一致）============
	// 1. 角点优先：鼠标距离四角 ≤ kCornerTol 场景单位 → 命中角
	// 2. 边其次：鼠标距离四条边 ≤ kEdgeTol 场景单位（且不命中角） → 命中边
	// 3. 都没命中：在矩形内部 → 返回 None（移动矩形）
	// 这样边框上的任何位置都能触发调整大小，不需要精确点把手方块。

	constexpr qreal kCornerTol = 20.0;   // 角判定半径（场景单位）
	constexpr qreal kEdgeTol  = 10.0;   // 边判定宽度（场景单位）

	const qreal px = scenePos.x();
	const qreal py = scenePos.y();
	const qreal left   = r.left();
	const qreal right  = r.right();
	const qreal top    = r.top();
	const qreal bottom = r.bottom();

	// --- 1. 角点判定 ---
	auto near = [&](qreal cx, qreal cy, qreal tol) -> bool {
		return std::abs(px - cx) <= tol && std::abs(py - cy) <= tol;
	};
	if (near(left,  top,    kCornerTol)) return TopLeft;
	if (near(right, top,    kCornerTol)) return TopRight;
	if (near(left,  bottom, kCornerTol)) return BottomLeft;
	if (near(right, bottom, kCornerTol)) return BottomRight;

	// --- 2. 边判定（排除角已命中的区域）---
	const bool inX = px >= left - kEdgeTol && px <= right + kEdgeTol;
	const bool inY = py >= top  - kEdgeTol && py <= bottom + kEdgeTol;

	if (inX && std::abs(py - top)    <= kEdgeTol) return Top;
	if (inX && std::abs(py - bottom) <= kEdgeTol) return Bottom;
	if (inY && std::abs(px - left)   <= kEdgeTol) return Left;
	if (inY && std::abs(px - right)  <= kEdgeTol) return Right;

	// --- 3. 矩形内部 → 移动 ---
	if (r.contains(scenePos)) return None;

	return None;
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::setRectClamped(const QRectF& r)
{
	QRectF clamped = r.normalized();
	if (clamped.width() < kMinSize) clamped.setWidth(kMinSize);
	if (clamped.height() < kMinSize) clamped.setHeight(kMinSize);
	setRect(clamped);
	update();
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
	if (event->button() != Qt::LeftButton) {
		QGraphicsRectItem::mousePressEvent(event);
		return;
	}

	const QPointF sp = event->pos();   // item 局部坐标
	m_pressMouseScene = event->scenePos();

	m_activeHandle = hitTest(sp);
	m_pressRectTopLeft = rect().topLeft();
	m_pressRectBottomRight = rect().bottomRight();
	m_shiftPressed = event->modifiers() & Qt::ShiftModifier;

	// 如果没命中任何把手，说明用户点在矩形内部——让基类处理（移动）
	if (m_activeHandle == None) {
		setFlag(ItemIsMovable, true);
		QGraphicsRectItem::mousePressEvent(event);
	} else {
		// 点了把手：我们自己接管调整大小
		setFlag(ItemIsMovable, false);
		event->accept();
	}
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
	// 正在调把手
	if (m_activeHandle != None && (event->buttons() & Qt::LeftButton)) {
		const QPointF delta = event->scenePos() - m_pressMouseScene;

		qreal x1 = m_pressRectTopLeft.x();
		qreal y1 = m_pressRectTopLeft.y();
		qreal x2 = m_pressRectBottomRight.x();
		qreal y2 = m_pressRectBottomRight.y();

		// 根据命中的把手调整对应的边
		switch (m_activeHandle) {
		case TopLeft:     x1 += delta.x(); y1 += delta.y(); break;
		case Top:         y1 += delta.y(); break;
		case TopRight:    x2 += delta.x(); y1 += delta.y(); break;
		case Left:        x1 += delta.x(); break;
		case Right:       x2 += delta.x(); break;
		case BottomLeft:  x1 += delta.x(); y2 += delta.y(); break;
		case Bottom:      y2 += delta.y(); break;
		case BottomRight: x2 += delta.x(); y2 += delta.y(); break;
		default: break;
		}

		// Shift 等比缩放（仅角把手）
		if (m_shiftPressed) {
			const bool isCorner = (m_activeHandle == TopLeft || m_activeHandle == TopRight
				|| m_activeHandle == BottomLeft || m_activeHandle == BottomRight);
			if (isCorner) {
				const qreal origW = m_pressRectBottomRight.x() - m_pressRectTopLeft.x();
				const qreal origH = m_pressRectBottomRight.y() - m_pressRectTopLeft.y();
				const qreal ratio = origW / origH;
				if (std::abs(x2 - x1) / std::abs(y2 - y1) > ratio) {
					// 宽变得比高大 → 用高算出宽
					const qreal newW = (y2 - y1) * ratio;
					if (m_activeHandle == TopLeft || m_activeHandle == BottomLeft)
						x1 = x2 - newW;
					else
						x2 = x1 + newW;
				} else {
					const qreal newH = (x2 - x1) / ratio;
					if (m_activeHandle == TopLeft || m_activeHandle == TopRight)
						y1 = y2 - newH;
					else
						y2 = y1 + newH;
				}
			}
		}

		setRectClamped(QRectF(QPointF(x1, y1), QPointF(x2, y2)));
		event->accept();
	} else {
		QGraphicsRectItem::mouseMoveEvent(event);
	}
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
	m_activeHandle = None;
	setFlag(ItemIsMovable, true);  // 恢复移动能力
	QGraphicsRectItem::mouseReleaseEvent(event);
}

// --------------------------------------------------------------------------
void ScreenshotRectItem::hoverMoveEvent(QGraphicsSceneHoverEvent* event)
{
	Handle h = hitTest(event->pos());
	switch (h) {
	case TopLeft: case BottomRight:
		setCursor(Qt::SizeFDiagCursor); break;
	case TopRight: case BottomLeft:
		setCursor(Qt::SizeBDiagCursor); break;
	case Top: case Bottom:
		setCursor(Qt::SizeVerCursor); break;
	case Left: case Right:
		setCursor(Qt::SizeHorCursor); break;
	default:
		setCursor(Qt::SizeAllCursor); break;
	}
	QGraphicsRectItem::hoverMoveEvent(event);
}
