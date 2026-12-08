#pragma once

class CDib;

// seed와 같은 색으로 이어진 영역(4방향)을 color로 칠한다.
// 재귀 대신 명시적 스택을 쓰는 스캔라인 방식이라 큰 영역에서도 스택 오버플로가 없다.
// 칠한 영역의 경계 사각형을 돌려준다. (바뀐 것이 없으면 빈 사각형)
CRect FloodFill(CDib& image, CPoint seed, COLORREF color);
