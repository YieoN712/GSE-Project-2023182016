# Project Documents

기획과 개발 문서를 이 폴더에 모았다. 저장소 전체 작업 지침인 [AGENTS.md](../AGENTS.md)는 루트에 유지한다.

| 문서 | 내용 |
|---|---|
| [프로젝트 기획서](Gray_Dawn_Ernheim_Project_Plan.md) | 게임 목표·설정·스토리·제작 범위와 변경 이력 |
| [튜토리얼 안내](Tutorial_Prototype.md) | 정비소 도입·조작·수리·의뢰와 버전별 기록 |
| [작업대 수리 미니게임](Repair_Minigame.md) | 3D 부품 회전·수리 지점·접점 고정·저장 |
| [첫 성장 레벨](First_Level_Prototype.md) | 일상 정비→침식 발견의 이야기·동물 반응·성장·저장과 확인 항목 |
| [마을 배치](Town_Layout_Update.md) | 도로·건물·출입구·밀도와 이동 중 준비 비용 |
| [시각 제작 기준](Steampunk_Art_Direction.md) | 19세기 스팀펑크 외형과 구역별 표현 |
| [캐릭터 모델 키트](Character_Kit.md) | Blender 파트 조합, 게임 적용과 모델 갱신 방법 |
| [Actor와 SceneGraph](Actor_Scene_Graph.md) | 객체 소유·계층·갱신·렌더링과 수명 관리 |
| [거리의 이동과 손님 의뢰](Town_Life_And_Story.md) | 차량 양보·성격별 보행·튜토리얼 이후 이야기 |
| [NPC·마을 모니터](Npc_Monitor.md) | 로컬 웹에서 NPC 목표·마을 분위기·몹 집계 확인 |
| [마을 배치도](Town_Layout.svg) | 고정 배치 데이터를 표시한 평면도 |
| [참고 자료](reference/README.md) | 콘셉트 이미지와 제작 원문 |

본문의 코드·데이터 경로는 별도 설명이 없으면 저장소 루트 기준이다. Markdown 링크는 각 문서 위치를 기준으로 연결한다. 문서마다 기록된 과거 버전과 최신 구현 기준을 구분하며 실제 상태는 코드와 최신 절을 함께 확인한다.

도시 배치와 광장 시설은 기획 2.8을 유지하고, 첫 이야기는 기획 2.9 기준이다. 생성 배치·도로 표면 검토 데이터는 [Town_Layout_Data.json](Town_Layout_Data.json)에 있다.
