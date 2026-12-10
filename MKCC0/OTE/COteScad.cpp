#include "COteScad.h"
#include "resource.h"
#include "framework.h"
#include "CCrane.H"
#include "COteEnv.h"
#include "COpePanel.h"
#include "CPanelWindow.h"
#include "CHelper.h"
#include "SmemMain.H"

extern vector<CBasicControl*>	VectCtrlObj;
extern BC_TASK_ID st_task_id;

extern CSharedMem* pOteEnvInfObj;
extern CSharedMem* pOteCsInfObj;
extern CSharedMem* pOteCcInfObj;
extern CSharedMem* pOteUiObj;

extern CSharedMem* pOteAuxAgObj;
extern CSharedMem* pOteAuxPolObj;
extern CSharedMem* pOteAuxCsObj;

extern CCrane* pCrane;
extern ST_DEVICE_CODE g_my_code;

ST_OTE_SCAD_MON1 COteScad::st_mon1;
ST_OTE_SCAD_MON2 COteScad::st_mon2;

ST_OTE_UI COteScad::st_work;


CPanelBase* pPanelBase;

extern ST_DRAWING_BASE		drawing_items;

static CSubPanelWindow* psubpanel = NULL;
//共有メモリ
static LPST_OTE_ENV_INF	pOteEnvInf;
static LPST_OTE_UI		pOteUI;
static LPST_OTE_CC_IF	pOteCCIf;
static LPST_OTE_CS_INF	pOteCsInf;

static LPST_OTE_AUX_AGENT_INF pOteAuxAgInf;
static LPST_OTE_AUX_POL_INF pOteAuxPolInf;
static LPST_OTE_AUX_CS_INF pOteAuxCsInf;

static COteEnv* pEnvObj;

static LARGE_INTEGER start_count_s, end_count_r;			//システムカウント
static LARGE_INTEGER frequency;								//システム周波数
static LONGLONG res_delay_max, res_delay_min = 10000000;	//応答時間

static wostringstream wos_msg;
/****************************************************************************/
/*   デフォルト関数											                    */
/****************************************************************************/
COteScad::COteScad() {
}
COteScad::~COteScad() {
	CPanelBase::close_drawing_base();
}

HRESULT COteScad::initialize(LPVOID lpParam) {

	//システム周波数読み込み
	QueryPerformanceFrequency(&frequency);

	HRESULT hr = S_OK;

	wos.str(L"初期化中…"); msg2host(wos.str());

	//### 出力用共有メモリ取得
	out_size = sizeof(ST_OTE_CC_IF);
	if (OK_SHMEM != pOteCcInfObj->create_smem(SMEM_OTE_CC_IF_NAME, out_size, MUTEX_OTE_CC_IF_NAME)) {
		err |= SMEM_NG_CS_INF; hr = S_FALSE;
	}
	set_outbuf(pOteCcInfObj->get_pMap());

	//### 共有メモリ取得
	pOteCCIf = (LPST_OTE_CC_IF)(pOteCcInfObj->get_pMap());
	pOteCsInf = (LPST_OTE_CS_INF)(pOteCsInfObj->get_pMap());
	pOteUI = (LPST_OTE_UI)pOteUiObj->get_pMap();
	pOteEnvInf = (LPST_OTE_ENV_INF)pOteEnvInfObj->get_pMap();

	pOteAuxAgInf = (LPST_OTE_AUX_AGENT_INF)pOteAuxAgObj->get_pMap();
	pOteAuxPolInf  = (LPST_OTE_AUX_POL_INF)pOteAuxPolObj->get_pMap();
	pOteAuxCsInf = (LPST_OTE_AUX_CS_INF)pOteAuxCsObj->get_pMap();


	if ((pOteCCIf == NULL) || (pOteCsInf == NULL) || (pOteUI == NULL) || (pOteEnvInf == NULL))
		hr = S_FALSE;

	if (hr == S_FALSE) {
		wos.str(L""); wos << L"Initialize : SMEM NG"; msg2listview(wos.str());
		return hr;
	};

	//### Environmentクラスインスタンスのポインタ取得
	pEnvObj = (COteEnv*)VectCtrlObj[st_task_id.ENV];

	//### パネル関連セットアップ
	CPanelBase::hr_init_setting = CPanelBase::setup_common_base(pOteUI);								//ベースクラス初期化
	CMainPanelWindow::set_up(pOteUI, pOteCsInf, pOteCCIf, pOteEnvInf, pOteAuxAgInf, pOteAuxPolInf, pOteAuxCsInf);		//メインパネルセットアップ

	//###  オペレーションパネル設定
	//Function mode RADIO1
	inf.panel_func_id = IDC_TASK_FUNC_RADIO1;
	SendMessage(GetDlgItem(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO1), BM_SETCHECK, BST_CHECKED, 0L);
	for (int i = 1; i < 6; i++)
		SendMessage(GetDlgItem(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO1 + i), BM_SETCHECK, BST_UNCHECKED, 0L);
	//モード設定0
	inf.mode_id = BC_ID_MODE0;
	SendMessage(GetDlgItem(inf.hwnd_opepane, IDC_TASK_MODE_RADIO0), BM_SETCHECK, BST_CHECKED, 0L);
	//モニタウィンドウテキスト	
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_MON_CHECK2, L"MKCC IF");
	set_item_chk_txt();
	set_panel_tip_txt();
	//モニタ２CB状態セット	
	if (st_mon2.hwnd_mon != NULL)
		SendMessage(GetDlgItem(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK1), BM_SETCHECK, BST_CHECKED, 0L);
	else
		SendMessage(GetDlgItem(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK1), BM_SETCHECK, BST_UNCHECKED, 0L);

	return hr;
}

HRESULT COteScad::routine_work(void* pObj) {
	if (inf.total_act % 20 == 0) {
		wos.str(L""); wos << inf.status << L":" << std::setfill(L'0') << std::setw(4) << inf.act_time;
		msg2host(wos.str());
	}
	input();
	parse();
	output();
	return S_OK;
}

int COteScad::input() {

	return S_OK;
}

int COteScad::parse() {
	//### PCパネル有効状態セット
	if (st_mon1.hwnd_mon != NULL)
		st_work.pc_pnl_active = L_ON;
	else 
		st_work.pc_pnl_active = L_OFF;

	set_panel_io();
	return S_OK;
}

int COteScad::output() {          //出力処理
//	memcpy_s(pOteUI, sizeof(ST_OTE_UI), &st_work, sizeof(ST_OTE_UI));
	memcpy(pOteUI->pnl_ctrl, st_work.pnl_ctrl, sizeof(pOteUI->pnl_ctrl));
	pOteUI->flt_req_code = st_work.flt_req_code;

	return STAT_OK;
}

int COteScad::close() {

	return 0;
}

HRESULT COteScad::open_ope_window() {

	WPARAM wp = MAKELONG(inf.index, WM_USER_WPH_OPEN_IF_WND);//HWORD:コマンドコード, LWORD:タスクインデックス
	LPARAM lp = BC_ID_MON1;
	SendMessage(inf.hwnd_opepane, WM_USER_TASK_REQ, wp, lp);

	return S_OK;
}

void COteScad::set_panel_io() {
	//st_workにセットしてoutput()で共有メモリへ出力する
	// !!GamePadの入力はMON1ウィンドウのTIMERでCSの共有メモリのGPAD情報をみてPanelBaseのオブジェクトにセットしている
	if (pPanelBase != NULL) {
		st_work.pnl_ctrl[OTE_PNL_CTRLS::estop]		= pPanelBase->pmainobjs->cb_estop->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::syukan_on]	= pPanelBase->pmainobjs->pb_syukan_on->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::syukan_off] = pPanelBase->pmainobjs->pb_syukan_off->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::remote]		= pPanelBase->pmainobjs->pb_remote->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::game_pad]	= pPanelBase->pmainobjs->pb_pad_mode->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::fault_reset]= pPanelBase->pmainobjs->pb_freset->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_mode]	= pPanelBase->pmainobjs->pb_assist_func->get();
					
		//### スイッチ
		if ((pOteCsInf->st_body.remote != CODE_PNL_COM_ACTIVE) || (pOteCsInf->ope_source_mode & OTE_OPE_SOURCE_CODE_OPEPNL)) {
			st_work.pnl_ctrl[OTE_PNL_CTRLS::mh_spd_mode]	= pOteCCIf->st_msg_pc_u_rcv.body.st.lamp[OTE_PNL_CTRLS::mh_spd_mode].st.com;	
			st_work.pnl_ctrl[OTE_PNL_CTRLS::bh_r_mode]		= pOteCCIf->st_msg_pc_u_rcv.body.st.lamp[OTE_PNL_CTRLS::bh_r_mode].st.com;		
		}
		else if(pOteCsInf->ope_source_mode & OTE_OPE_SOURCE_CODE_PCPNL) {
			st_work.pnl_ctrl[OTE_PNL_CTRLS::mh_spd_mode]	= pPanelBase->psubobjs->rdo_mh_spd_mode->get();
			st_work.pnl_ctrl[OTE_PNL_CTRLS::bh_r_mode]		= pPanelBase->psubobjs->rdo_bh_r_mode->get();
		}
		else;

		//### 映像遅延チェック操作関連
		st_work.pnl_ctrl[OTE_PNL_CTRLS::v_delay_auto_prm]	= pPanelBase->psubobjs->pb_v_delay_chk_prm_auto_set->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::v_delay_save_prm]	= pPanelBase->psubobjs->pb_v_delay_chk_prm_save->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::v_delay_load_prm]	= pPanelBase->psubobjs->pb_v_delay_chk_prm_load->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::v_delay_device]		= pPanelBase->psubobjs->cb_v_delay_chk_device->get();

		//### 自動設定関連
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_set]		= pPanelBase->psubobjs->pb_auto_set->get();				//auto set PB
		st_work.pnl_ctrl[OTE_PNL_CTRLS::job_clear]		= pPanelBase->psubobjs->pb_job_clear->get();			//job clear PB

		//自動のタイプはauto_setボタンがONの時ラジオボタンの設定値を出力してコマンド送信とする
		//if (!st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_set])
		//	pPanelBase->psubobjs->rdo_auto_type->set(-1);
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_type]		= pPanelBase->psubobjs->rdo_auto_type->get() + ID_JOBTYPE_GBC_TEST0;

		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm1]		= pPanelBase->psubobjs->ed_auto_prm1->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm2]		= pPanelBase->psubobjs->ed_auto_prm2->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm3]		= pPanelBase->psubobjs->ed_auto_prm3->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm4]		= pPanelBase->psubobjs->ed_auto_prm4->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm5]		= pPanelBase->psubobjs->ed_auto_prm5->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm6]		= pPanelBase->psubobjs->ed_auto_prm6->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm7]		= pPanelBase->psubobjs->ed_auto_prm7->get();
		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_prm8]		= pPanelBase->psubobjs->ed_auto_prm8->get();

		st_work.pnl_ctrl[OTE_PNL_CTRLS::auto_act_dbg]	= pPanelBase->psubobjs->cb_auto_act_dbg->get();


		//### ノッチ指令
		st_work.pnl_ctrl[OTE_PNL_CTRLS::notch_mh];
		st_work.pnl_ctrl[OTE_PNL_CTRLS::notch_bh];
		st_work.pnl_ctrl[OTE_PNL_CTRLS::notch_sl];
		st_work.pnl_ctrl[OTE_PNL_CTRLS::notch_gt];
		st_work.pnl_ctrl[OTE_PNL_CTRLS::notch_ah];

		//故障情報要求コード
		st_work.flt_req_code = pPanelBase->psubobjs->flt_req_code;
	}
	return;
}

/****************************************************************************/
/*   タスク設定タブパネルウィンドウのコールバック関数                       */
/****************************************************************************/
LRESULT CALLBACK COteScad::PanelProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) {

	switch (msg) {
	case WM_USER_TASK_REQ: {
		//メインスレッドからウィンドウを開く様にする。そうしないとうまくウィンドウが表示できない
		if (HIWORD(wp) == WM_USER_WPH_OPEN_IF_WND) {
			wos.str(L"");
			if (lp == BC_ID_MON1) st_mon1.hwnd_mon = open_monitor_wnd(hDlg, (int)lp);
			if (lp == BC_ID_MON2) st_mon2.hwnd_mon = open_monitor_wnd(hDlg, (int)lp);
		}
		else if (wp == WM_USER_WPH_CLOSE_IF_WND) 	close_monitor_wnd(lp);
		else;
	}break;
	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case IDC_TASK_FUNC_RADIO1:
		case IDC_TASK_FUNC_RADIO2:
		case IDC_TASK_FUNC_RADIO3:
		case IDC_TASK_FUNC_RADIO4:
		case IDC_TASK_FUNC_RADIO5:
		case IDC_TASK_FUNC_RADIO6:
		{
			inf.panel_func_id = LOWORD(wp);
			set_panel_tip_txt();
			set_item_chk_txt();
			set_PNLparam_value(0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
		}break;
		case IDC_TASK_ITEM_CHECK1: {
			switch (inf.panel_func_id) {
			case IDC_TASK_FUNC_RADIO4:
				set_item_chk_txt();
				break;
			default:break;
			}

		}break;
		case IDC_TASK_ITEM_CHECK2:
		case IDC_TASK_ITEM_CHECK3:
		case IDC_TASK_ITEM_CHECK4:
		case IDC_TASK_ITEM_CHECK5:
		case IDC_TASK_ITEM_CHECK6:
		{
			if (IsDlgButtonChecked(hDlg, LOWORD(wp)) == BST_CHECKED)
				inf.panel_act_chk[inf.panel_func_id - IDC_TASK_FUNC_RADIO1][LOWORD(wp) - IDC_TASK_ITEM_CHECK1] = true;
			else
				inf.panel_act_chk[inf.panel_func_id - IDC_TASK_FUNC_RADIO1][LOWORD(wp) - IDC_TASK_ITEM_CHECK1] = false;
		}break;
		case IDSET:
		{
			wstring wstr, wstr_tmp;

			wstr += L"Param 1(d):";
			int n = GetDlgItemText(hDlg, IDC_TASK_EDIT1, (LPTSTR)wstr_tmp.c_str(), 128);
			msg2listview(wstr);

		}break;
		case IDRESET:
		{
			set_PNLparam_value(0.0, 0.0, 0.0, 0.0, 0.0, 0.0);

		}break;
		case IDC_TASK_MODE_RADIO0:
		{
			inf.mode_id = BC_ID_MODE0;
		}break;
		case IDC_TASK_MODE_RADIO1:
		{
			inf.mode_id = BC_ID_MODE1;
		}break;
		case IDC_TASK_MODE_RADIO2:
		{
			inf.mode_id = BC_ID_MODE2;
		}break;
		case IDC_TASK_MON_CHECK1:
		{
			if (IsDlgButtonChecked(hDlg, IDC_TASK_MON_CHECK1) == BST_CHECKED) {

				pOteEnvInf->selected_crane = 0xFFFF;
				open_monitor_wnd(inf.hwnd_parent, BC_ID_MON1);
			}
			else {
				close_monitor_wnd(BC_ID_MON1);
			}
		}break;
		case IDC_TASK_MON_CHECK2: {
			if (IsDlgButtonChecked(hDlg, IDC_TASK_MON_CHECK2) == BST_CHECKED) {
				show_monitor_wnd(BC_ID_MON2);
			}
			else {
				hide_monitor_wnd(BC_ID_MON2);
			}
		}break;
		}
	}
	return 0;
};

/****************************************************************************/
/*   モニタウィンドウ									                    */
/****************************************************************************/
static bool is_initial_draw_mon1 = false;

static CPanelBase** ppPanelBase;
static bool is_initial_draw_main = false;
static CSubPanelWindow* pSubPanelWnd;


LRESULT CALLBACK COteScad::Mon1Proc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp) {
	
	switch (msg)
	{
	case WM_CREATE: {
		InitCommonControls();//コモンコントロール初期化
		HINSTANCE hInst = (HINSTANCE)GetModuleHandle(0);
		pOteUI->hWnd_crane_ope_panel = hWnd;
		break;
	}

	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hWnd, &ps);
		EndPaint(hWnd, &ps);
	}break;
	case WM_DESTROY: {
		st_mon1.hwnd_mon = NULL;
		pOteUI->hWnd_crane_ope_panel = NULL;
		KillTimer(hWnd, OTE_SCAD_ID_MON1_TIMER);
		//### オープニング画面を再表示
		pEnvObj->open_opening_window();

	}break;
	default:
		return DefWindowProc(hWnd, msg, wp, lp);
	}
	return S_OK;
};

//static wostringstream mon2wos;
LRESULT CALLBACK COteScad::Mon2Proc(HWND hWnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg)
	{
	case WM_CREATE: {
		InitCommonControls();//コモンコントロール初期化
		HINSTANCE hInst = (HINSTANCE)GetModuleHandle(0);
		//ウィンドウにコントロール追加
		//STATIC,LABEL
		for (int i = OTE_SCAD_ID_MON2_STATIC_UNI; i <= OTE_SCAD_ID_MON2_STATIC_MSG; i++) {
			st_mon2.hctrl[i] = CreateWindowW(TEXT("STATIC"), st_mon2.text[i], WS_CHILD | WS_VISIBLE | SS_LEFT,
				st_mon2.pt[i].x, st_mon2.pt[i].y, st_mon2.sz[i].cx, st_mon2.sz[i].cy,
				hWnd, (HMENU)(OTE_SCAD_ID_MON2_CTRL_BASE + i), hInst, NULL);
		}
		//RADIO PB
		for (int i = OTE_SCAD_ID_MON2_RADIO_RCV; i <= OTE_SCAD_ID_MON2_RADIO_INFO; i++) {
			if (i == OTE_SCAD_ID_MON2_RADIO_RCV) {
				st_mon2.hctrl[i] = CreateWindowW(TEXT("BUTTON"), st_mon2.text[i], WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_GROUP,
					st_mon2.pt[i].x, st_mon2.pt[i].y, st_mon2.sz[i].cx, st_mon2.sz[i].cy,
					hWnd, (HMENU)(OTE_SCAD_ID_MON2_CTRL_BASE + i), hInst, NULL);

				st_mon2.sock_inf_id = OTE_SCAD_ID_MON2_RADIO_RCV;
				SendMessage(st_mon2.hctrl[i], BM_SETCHECK, BST_CHECKED, 0L);
			}
			else
				st_mon2.hctrl[i] = CreateWindowW(TEXT("BUTTON"), st_mon2.text[i], WS_CHILD | WS_VISIBLE | BS_AUTORADIOBUTTON | BS_PUSHLIKE,
					st_mon2.pt[i].x, st_mon2.pt[i].y, st_mon2.sz[i].cx, st_mon2.sz[i].cy,
					hWnd, (HMENU)(OTE_SCAD_ID_MON2_CTRL_BASE + i), hInst, NULL);
		}

		UINT rtn = SetTimer(hWnd, OTE_SCAD_ID_MON2_TIMER, OTE_SCAD_PRM_MON2_TIMER_MS, NULL);
	}break;
	case WM_COMMAND: {
		int wmId = LOWORD(wp);
		// 選択されたメニューの解析:
		int _Id = wmId - OTE_SCAD_ID_MON2_CTRL_BASE;
		// 選択されたメニューの解析:
		switch (_Id)
		{
		case OTE_SCAD_ID_MON2_RADIO_RCV: {
			st_mon2.sock_inf_id = OTE_SCAD_ID_MON2_RADIO_RCV;
		}break;
		case OTE_SCAD_ID_MON2_RADIO_SND: {
			st_mon2.sock_inf_id = OTE_SCAD_ID_MON2_RADIO_SND;
		}break;
		case OTE_SCAD_ID_MON2_RADIO_INFO: {
			st_mon2.sock_inf_id = OTE_SCAD_ID_MON2_RADIO_INFO;
		}break;
		default:
			return DefWindowProc(hWnd, msg, wp, lp);
		}break;
	}
	case WM_TIMER: {

	}break;
	case WM_PAINT: {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hWnd, &ps);
		EndPaint(hWnd, &ps);
	}break;
	case WM_DESTROY: {
		KillTimer(hWnd, OTE_SCAD_ID_MON2_TIMER);
		st_mon2.hwnd_mon = NULL;
	}break;
	default:
		return DefWindowProc(hWnd, msg, wp, lp);
	}

	return S_OK;
}

HWND COteScad::open_monitor_wnd(HWND h_parent_wnd, int id) {

	InitCommonControls();//コモンコントロール初期化
	HINSTANCE hInst = GetModuleHandle(0);

	WNDCLASSEXW wcex = {};
//	ATOM fb = RegisterClassExW(&wcex);

	if (id == BC_ID_MON1) {

		CMainPanelWindow* pMainWnd = new CMainPanelWindow(
			hInst, h_parent_wnd,
			pOteEnvInf->selected_crane,
			pOteEnvInf->selected_crane,
			&pPanelBase
		);

		//ウィンドウの透過設定(アルファブレンド:ウィンドウ全体の不透明度を200/255に設定)
		//SetWindowLongPtr(pMainWnd->hPnlWnd, GWL_EXSTYLE, GetWindowLongPtr(pMainWnd->hPnlWnd, GWL_EXSTYLE) | WS_EX_LAYERED);
		//BOOL b = SetLayeredWindowAttributes(pMainWnd->hPnlWnd, 0, 200, LWA_ALPHA);
		
		//show_monitor_wnd(id);

		ShowWindow(pMainWnd->hPnlWnd, SW_SHOW);
		UpdateWindow(pMainWnd->hPnlWnd);
		st_mon1.is_monitor_active = true;

		wos.str(L"");
		if (pMainWnd->hPnlWnd != NULL) wos << L"Succeed CRANE ID:"<< pPanelBase->get_crane_id() << L" Open";
		else                          wos << L"!! Failed  CRANE ID: << pPanelBase->get_crane_id()";
		msg2listview(wos.str());

		return pMainWnd->hPnlWnd;

	}
	else if (id == BC_ID_MON2) {//通信用ウィンドウ
		wcex.cbSize = sizeof(WNDCLASSEX);
		wcex.style = CS_HREDRAW | CS_VREDRAW;
		wcex.lpfnWndProc = Mon2Proc;
		wcex.cbClsExtra = 0;
		wcex.cbWndExtra = 0;
		wcex.hInstance = hInst;
		wcex.hIcon = NULL;
		wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
		wcex.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
		wcex.lpszMenuName = TEXT("OTE_SCAD_MON2");
		wcex.lpszClassName = TEXT("OTE_SCAD_MON2");
		wcex.hIconSm = NULL;

		ATOM fb = RegisterClassExW(&wcex);

		st_mon2.hwnd_mon  = CreateWindowW(TEXT("OTE_SCAD_MON2"), TEXT("OTE_SCAD_MON2"), WS_OVERLAPPEDWINDOW,
			OTE_SCAD_MON2_WND_X, OTE_SCAD_MON2_WND_Y, OTE_SCAD_MON2_WND_W, OTE_SCAD_MON2_WND_H,
			h_parent_wnd, nullptr, hInst, nullptr);

		//show_monitor_wnd(id);MON2はオープン時表示しない

		wos.str(L"");
		if (st_mon2.hwnd_mon != NULL) wos << L"Succeed : MON2 open";
		else                          wos << L"!! Failed : MON2 open";
		msg2listview(wos.str());


		return st_mon2.hwnd_mon;
	}
	else
	{
		return NULL;
	};

	return NULL;
}
void COteScad::close_monitor_wnd(int id) {
	wos.str(L"");
	if (id == BC_ID_MON1) {
		DestroyWindow(st_mon1.hwnd_mon);
		wos << L"MON1 closed";
	}
	else if (id == BC_ID_MON2) {
		DestroyWindow(st_mon2.hwnd_mon);
		wos << L"MON2 closed";
	}
	else;
	msg2listview(wos.str());
	return;
}
void COteScad::show_monitor_wnd(int id) {
	if ((id == BC_ID_MON1) && (st_mon1.hwnd_mon != NULL)) {
		ShowWindow(st_mon1.hwnd_mon, SW_SHOW);
		UpdateWindow(st_mon1.hwnd_mon);
		st_mon1.is_monitor_active = true;
	}
	else if ((id == BC_ID_MON2) && (st_mon2.hwnd_mon != NULL)) {
		ShowWindow(st_mon2.hwnd_mon, SW_SHOW);
		UpdateWindow(st_mon2.hwnd_mon);
		st_mon2.is_monitor_active = true;
	}
	else;
	return;
}
void COteScad::hide_monitor_wnd(int id) {
	if ((id == BC_ID_MON1) && (st_mon1.hwnd_mon != NULL)) {
		ShowWindow(st_mon1.hwnd_mon, SW_HIDE);
		st_mon1.is_monitor_active = false;
	}
	else if ((id == BC_ID_MON2) && (st_mon2.hwnd_mon != NULL)) {
		ShowWindow(st_mon2.hwnd_mon, SW_HIDE);
		st_mon2.is_monitor_active = false;
	}
	else;
	return;
}

///###	タブパネルのListViewにメッセージを出力
void COteScad::msg2listview(wstring wstr) {

	const wchar_t* pwc; pwc = wstr.c_str();

	inf.hwnd_msglist = GetDlgItem(inf.hwnd_opepane, IDC_LIST1);
	LVITEM item = {};

	item.mask = LVIF_TEXT;
	item.pszText = (wchar_t*)pwc;								// テキスト
	item.iItem = inf.panel_msglist_count % BC_LISTVIEW_ROW_MAX;	// 番号
	item.iSubItem = 1;											// サブアイテムの番号
	ListView_SetItem(inf.hwnd_msglist, &item);

	SYSTEMTIME st; TCHAR tbuf[32];
	::GetLocalTime(&st);
	wsprintf(tbuf, L"%02d:%02d:%02d.%01d", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds / 100);

	item.pszText = tbuf;   // テキスト
	item.iSubItem = 0;											// サブアイテムの番号
	ListView_SetItem(inf.hwnd_msglist, &item);

	//InvalidateRect(inf.hWnd_msgList, NULL, TRUE);
	inf.panel_msglist_count++;
	return;
}
void COteScad::set_PNLparam_value(float p1, float p2, float p3, float p4, float p5, float p6) {
	wstring wstr;
	wstr += std::to_wstring(p1); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT1), wstr.c_str()); wstr.clear();
	wstr += std::to_wstring(p2); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT2), wstr.c_str()); wstr.clear();
	wstr += std::to_wstring(p3); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT3), wstr.c_str()); wstr.clear();
	wstr += std::to_wstring(p4); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT4), wstr.c_str()); wstr.clear();
	wstr += std::to_wstring(p5); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT5), wstr.c_str()); wstr.clear();
	wstr += std::to_wstring(p6); SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_TASK_EDIT6), wstr.c_str());
}
//タブパネルのEdit Box説明テキストを設定
void COteScad::set_panel_tip_txt() {
	wstring wstr_type; wstring wstr;
	switch (inf.panel_func_id) {
	case IDC_TASK_FUNC_RADIO4: {
		wstr = L"1:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM3), wstr.c_str());
		wstr = L"2:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM4), wstr.c_str());
		wstr = L"3:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM5), wstr.c_str());
		wstr = L"4:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM6), wstr.c_str());
		wstr = L"5:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM7), wstr.c_str());
		wstr = L"6:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM8), wstr.c_str());
	}break;
	case IDC_TASK_FUNC_RADIO1:
	case IDC_TASK_FUNC_RADIO2:
	case IDC_TASK_FUNC_RADIO3:
	case IDC_TASK_FUNC_RADIO5:
	case IDC_TASK_FUNC_RADIO6:
	default:
	{
		wstr = L"1:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM3), wstr.c_str());
		wstr = L"2:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM4), wstr.c_str());
		wstr = L"3:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM5), wstr.c_str());
		wstr = L"4:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM6), wstr.c_str());
		wstr = L"5:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM7), wstr.c_str());
		wstr = L"6:-";
		SetWindowText(GetDlgItem(inf.hwnd_opepane, IDC_STATIC_ITEM8), wstr.c_str());
	}break;
	}
	return;
}
//タブパネルのFunctionボタンのStaticテキストを設定
void COteScad::set_func_pb_txt() {
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO1, L"MKCC IF");
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO2, L"-");
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO3, L"-");
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO4, L"-");
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO5, L"-");
	SetDlgItemText(inf.hwnd_opepane, IDC_TASK_FUNC_RADIO6, L"-");
	return;
}
//タブパネルのItem chkテキストを設定
void COteScad::set_item_chk_txt() {
	wstring wstr_type; wstring wstr;
	switch (inf.panel_func_id) {
	case IDC_TASK_FUNC_RADIO1: {
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK1, L"WND");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK2, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK3, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK4, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK5, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK6, L"-");
	}break;

	case IDC_TASK_FUNC_RADIO2:
	case IDC_TASK_FUNC_RADIO3:
	case IDC_TASK_FUNC_RADIO4:
	case IDC_TASK_FUNC_RADIO5:
	case IDC_TASK_FUNC_RADIO6:
	default:
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK1, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK2, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK3, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK4, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK5, L"-");
		SetDlgItemText(inf.hwnd_opepane, IDC_TASK_ITEM_CHECK6, L"-");
		break;
	}
	return;
}
