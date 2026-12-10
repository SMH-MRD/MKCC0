#pragma once

#include <windows.h>
#include <string>

#include "SmemOte.H"
#include "SmemAux.h"
#include "CGraphicWindow.h"

#define SUB_PNL_WND_X				125
#define SUB_PNL_WND_Y				540
#define SUB_PNL_WND_W				640
#define SUB_PNL_WND_H				500



#define ID_SUB_PANEL_TIMER			60265
#define ID_SUB_PANEL_TIMER_MS		200
#define ID_SUB_PANEL_TIMER_MS100	100

#define SUB_PNL_CAM_VIEW_X			43
#define SUB_PNL_CAM_VIEW_Y			40

#define PRM_SUB_PANEL_CAM_RETIO		4	//振れセンサ解像度/カメラ表示ウィンドウ解像度
#define PRM_SUB_PANEL_CAM_LED_R		5	//振れセンサターゲット位置表示サイズの半径
#define PRM_SUB_PANEL_CAM_LED_D		10	//振れセンサターゲット位置表示サイズの直径

#define SUB_PNL_CAM_VIEW_SWAY		0	//カメラサブウィンドウの表示　振れセンサ
#define SUB_PNL_CAM_VIEW_VDLY		1	//カメラサブウィンドウの表示　映像遅延カメラ

class CSubPanelWindow {

public:
	CSubPanelWindow(HINSTANCE hInstance, HWND hParent, int _crane_id, int wnd_code, CPanelBase* pPanelBase);
	~CSubPanelWindow();

	static int crane_id;
	static int wnd_code;
	
	static LPST_OTE_UI pUi;
	static LPST_OTE_CS_INF pCsInf;
	static LPST_OTE_CC_IF pCcIf;
	static LPST_OTE_ENV_INF pOteEnvInf;

	static LPST_OTE_AUX_AGENT_INF pOteAuxAgInf;
	static LPST_OTE_AUX_POL_INF pOteAuxPolInf;
	
	static CPanelBase* pPanelBase;
	static HWND hPnlWnd;//生成したパネルのウィンドウハンドル
	static HWND hParentWnd;//親ウィンドウハンドル

	static PINT16 pflt_plc;

	static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcFlt(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcSet(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcCom(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcCam(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcStat(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);

	static void SetFltToListView(HWND hlv,int code,int i);
	static void ClearFltListView(HWND hlv, bool is_init,int i);
	static void DeleteFltListItem(HWND hlv,int i);
	static void OnPaintFlt(HDC hdc,HWND hwnd);
	static void OnPaintCam(HDC hdc, HWND hwnd);
		
	static int close();
	static void set_up(LPST_OTE_UI _pUi, LPST_OTE_CS_INF _pCsInf, LPST_OTE_CC_IF _pCcIf, LPST_OTE_ENV_INF pOteEnvInf, LPST_OTE_AUX_AGENT_INF _pOteAuxAgInf, LPST_OTE_AUX_POL_INF _pOteAuxPolInf,int _crane_id);
	
};

#define CODE_OTE_PNL_TYPE_MAIN			  CRANE_ID_NULL
#define CODE_OTE_PNL_TYPE_MAIN_HHGH29     CRANE_ID_HHGH29

#define MAIN_PNL_WND_X             0//1920 
#define MAIN_PNL_WND_Y             0
#define MAIN_PNL_WND_W             1920
//#define MAIN_PNL_WND_H             1080
#define MAIN_PNL_WND_H             1200

#define ID_MAIN_PANEL_TIMER		  60264
#define ID_MAIN_PANEL_TIMER_MS	  100

/// <summary>
/// MainWindowのクレーンごとのコールバック関数を定義するクラス
/// MainWindowは、Scadaのメインパネルウィンドウであり、クレーンごとに異なる動作をするためのクラスです。
/// </summary>
class CMainPanelWindow {
private:
	LRESULT(CALLBACK* pMainWndProc)(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) = WndProc;

public:
	static HWND hPnlWnd;//生成したパネルのウィンドウハンドル
	static HWND hParentWnd;//親ウィンドウハンドル

	CMainPanelWindow(HINSTANCE hInstance, HWND hParent, int _crane_id, int wnd_code, CPanelBase** _ppPanelBase);
	~CMainPanelWindow();

	static int crane_id;
	static int wnd_code;

	static LPST_OTE_UI pUi;
	static LPST_OTE_CS_INF pCsInf;
	static LPST_OTE_CC_IF pCcIf;
	static LPST_OTE_ENV_INF pOteEnvInf;

	static LPST_OTE_AUX_AGENT_INF	pOteAuxAgInf;
	static LPST_OTE_AUX_POL_INF	pOteAuxPolInf;
	static LPST_OTE_AUX_CS_INF	pOteAuxCsInf;

	static CSubPanelWindow* pSubPanelWnd;
	static CGraphicWindow* pGWnd;

	static CPanelBase** ppPanelBase;
	static CPanelBase* pPanelBase;

	static LRESULT CALLBACK WndProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK WndProcJC(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	
	static int close();
	static void set_up(LPST_OTE_UI _pUi, LPST_OTE_CS_INF _pCsInf, LPST_OTE_CC_IF _pCcIf, LPST_OTE_ENV_INF pOteEnvInf, LPST_OTE_AUX_AGENT_INF pOteAuxAgInf, LPST_OTE_AUX_POL_INF	pOteAuxPolInf,LPST_OTE_AUX_CS_INF _pOteAuxCsInf) ;

};

