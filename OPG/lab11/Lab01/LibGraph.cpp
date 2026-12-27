#include "stdafx.h"

void SaveToFile(const char* filename, CMatrix& X, CMatrix& Y)
{
	std::ofstream fout(filename);
	if (!fout.is_open()) return;
	for (int i = 0; i < X.rows(); i++)
	{
		fout << X(i) << "\t" << Y(i) << "\n";
	}
	fout.close();
}

double Lagr(CMatrix& X, CMatrix& Y, double x)
{
	int size = X.rows();
	double lagrange_pol = 0;
	double basics_pol;

	for (int i = 0; i < size; i++)
	{
		basics_pol = 1;
		for (int j = 0; j < size; j++)
		{
			if (j == i)
				continue;
			basics_pol *= (x - X(j)) / (X(i) - X(j));
		}
		lagrange_pol += basics_pol * Y(i);
	}
	return lagrange_pol;
}

void Bezier(CMatrix& X, CMatrix& Y, CMatrix& XB, CMatrix& YB, int M)
{
	int N = X.rows();
	XB.RedimMatrix(M + 1);
	YB.RedimMatrix(M + 1);

	double dt = 1.0 / M;
	CMatrix RX(N), RY(N);

	XB(0) = X(0);
	YB(0) = Y(0);

	for (int k = 1; k <= M; k++)
	{
		double t = k * dt;
		for (int i = 0; i < N; i++)
		{
			RX(i) = X(i);
			RY(i) = Y(i);
		}
		for (int j = N - 1; j > 0; j--)
		{
			for (int i = 0; i < j; i++)
			{
				RX(i) = RX(i) + t * (RX(i + 1) - RX(i));
				RY(i) = RY(i) + t * (RY(i + 1) - RY(i));
			}
		}
		XB(k) = RX(0);
		YB(k) = RY(0);
	}
}

CRectD::CRectD(double l, double t, double r, double b)
{
	left = l;
	top = t;
	right = r;
	bottom = b;
}

void CRectD::SetRectD(double l, double t, double r, double b)
{
	left = l;
	top = t;
	right = r;
	bottom = b;
}

CSizeD CRectD::SizeD()
{
	CSizeD cz;
	cz.cx = fabs(right - left);
	cz.cy = fabs(top - bottom);
	return cz;
}

CMatrix SpaceToWindow(CRectD& RS, CRect& RW)
{
	CMatrix M(3, 3);
	CSize sz = RW.Size();
	int dwx = sz.cx;
	int dwy = sz.cy;
	CSizeD szd = RS.SizeD();

	double dsx = szd.cx;
	double dsy = szd.cy;

	double kx = (double)dwx / dsx;
	double ky = (double)dwy / dsy;

	M(0, 0) = kx;  M(0, 1) = 0;    M(0, 2) = (double)RW.left - kx * RS.left;
	M(1, 0) = 0;   M(1, 1) = -ky;  M(1, 2) = (double)RW.bottom + ky * RS.bottom;
	M(2, 0) = 0;   M(2, 1) = 0;    M(2, 2) = 1;
	return M;
}

void CPlot2D::SetPenLine(CMyPen& PLine)
{
	PenLine.PenStyle = PLine.PenStyle;
	PenLine.PenWidth = PLine.PenWidth;
	PenLine.PenColor = PLine.PenColor;
}

void CPlot2D::SetPenAxis(CMyPen& PAxis)
{
	PenAxis.PenStyle = PAxis.PenStyle;
	PenAxis.PenWidth = PAxis.PenWidth;
	PenAxis.PenColor = PAxis.PenColor;
}

void CPlot2D::SetParams(CMatrix& XX, CMatrix& YY, CRect& RWX)
{
	int nRowsX = XX.rows();
	int nRowsY = YY.rows();
	X.RedimMatrix(nRowsX);
	Y.RedimMatrix(nRowsY);
	X = XX;
	Y = YY;
	double x_max = X.MaxElement();
	double x_min = X.MinElement();
	double y_max = Y.MaxElement();
	double y_min = Y.MinElement();
	RS.SetRectD(x_min, y_max, x_max, y_min);
	RW.SetRect(RWX.left, RWX.top, RWX.right, RWX.bottom);
	K = SpaceToWindow(RS, RW);
}

void CPlot2D::GetWindowCoords(double xs, double ys, int& xw, int& yw)
{
	CMatrix V(3), W(3);
	V(2) = 1;
	V(0) = xs;
	V(1) = ys;
	W = K * V;
	xw = (int)W(0);
	yw = (int)W(1);
}

void CPlot2D::Draw(CDC& dc, int Ind1, int Ind2)
{
	double xs, ys;
	int xw, yw;
	if (Ind1 == 1) dc.Rectangle(RW);
	if (Ind2 == 1)
	{
		CPen MyPen(PenAxis.PenStyle, PenAxis.PenWidth, PenAxis.PenColor);
		CPen* pOldPen = dc.SelectObject(&MyPen);
		if (RS.left * RS.right < 0)
		{
			xs = 0; ys = RS.top;
			GetWindowCoords(xs, ys, xw, yw);
			dc.MoveTo(xw, yw);

			xs = 0; ys = RS.bottom;
			GetWindowCoords(xs, ys, xw, yw);
			dc.LineTo(xw, yw);
		}
		if (RS.top * RS.bottom < 0)
		{
			xs = RS.left; ys = 0;
			GetWindowCoords(xs, ys, xw, yw);
			dc.MoveTo(xw, yw);

			xs = RS.right; ys = 0;
			GetWindowCoords(xs, ys, xw, yw);
			dc.LineTo(xw, yw);
		}
		dc.SelectObject(pOldPen);
	}

	DrawCurve(dc, X, Y);
}

void CPlot2D::DrawCurve(CDC& dc, CMatrix& XC, CMatrix& YC)
{
	double xs, ys;
	int xw, yw;
	CPen MyPen(PenLine.PenStyle, PenLine.PenWidth, PenLine.PenColor);
	CPen* pOldPen = dc.SelectObject(&MyPen);

	xs = XC(0); ys = YC(0);
	GetWindowCoords(xs, ys, xw, yw);
	dc.MoveTo(xw, yw);

	for (int i = 1; i < XC.rows(); i++)
	{
		xs = XC(i); ys = YC(i);
		GetWindowCoords(xs, ys, xw, yw);
		dc.LineTo(xw, yw);
	}
	dc.SelectObject(pOldPen);
}

void CPlot2D::DrawBezier(CDC& dc, int NT)
{
	CMatrix XB, YB;
	Bezier(X, Y, XB, YB, NT);
	DrawCurve(dc, XB, YB);
}