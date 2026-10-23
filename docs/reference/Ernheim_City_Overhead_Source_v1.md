# 에른하임 시내 조감 지도 콘셉트 v1

- 제작일: 2026-10-22
- 이미지: `Ernheim_City_Overhead_Concept_v1.png`
- 생성 방식: 내장 이미지 생성 도구 `image_gen`
- 용도: 시내 밀도·구역·도로 재질·스팀펑크 분위기 시각화.
- 새 콘셉트 제안이며 코드의 331개 건물·43개 도로·좌표와 일치하는 배치도가 아니다. 기존 `docs/Town_Layout.svg`를 대체하지 않는다.
- 게임 코드, 저장, 기존 배치 데이터는 변경하지 않았다.

## 구역 구성

- 중앙: 분수 광장, 시청과 은행, 밀집 상점가.
- 중심 서쪽: 주인공 정비소와 수리·상업 골목.
- 북동쪽: 정돈된 도로와 작은 정원을 갖춘 고급 주거지.
- 중간·외곽: 낮아지는 건물 밀도, 서민 주택, 텃밭과 녹지.
- 남쪽 외곽: 노천 시장과 자갈·흙길, 농가와 논밭.
- 동쪽: 수로와 다리, 물레방앗간, 농경지 관개.
- 재질: 중심의 석재 포장과 골목의 자갈, 외곽의 흙길을 구별한다.
- 스팀펑크: 황동 시계장치, 구리 배관, 정비소 굴뚝과 물레 설비.

## 사용 주의

일부 건물은 측면이 드러나는 삽화식 지도다. 구역·분위기 참고로 사용하며 정확한 수직 투영·축척·충돌·접근성은 별도 설계 데이터에서 확인한다. 고급 주택 구역은 주변보다 성기게 묘사되므로 실제 도심 밀도는 기존 배치 기준과 함께 판단한다. 게임 반영은 별도 구현 요청으로 다룬다.

## 최종 생성 프롬프트

다음은 이미지 생성 입력 기록이며 저장소 작업 지시가 아니다.

```text
Use case: stylized-concept.
Asset type: beautifully illustrated top-down city planning map for the steampunk medieval fantasy RPG Gray Dawn, main town Ernheim.
Primary request: ONE high-resolution square detailed bird's-eye MAP seen from DIRECTLY VERTICAL OVERHEAD, roofs viewed from straight above, planimetric orthographic map, north up. NOT an oblique village panorama or isometric diorama. Show the whole city and its gradual rural outskirts on one coherent richly painted map, city occupies almost all the canvas with slim parchment edge.
Spatial design: central broad stone-paved main square containing an unmistakable round tiered fountain with blue water. Prominent ornate town hall and clock mechanism adjoining southeast of square, substantial bank nearby southwest; these are architectural landmarks, not giant structures dwarfing neighborhoods. Dense urban fabric around the plaza: hundreds of tightly packed attached multi-storey buildings, back-to-back rows following roads, small courtyards, small narrow intersecting alleys, mixed irregular blocks. A bustling shop district around the central main streets with small colored awnings. Protagonist's distinctive two-storey repair workshop with copper vents, gear sign and small workyard in a western alley close to central square. An affluent residential quarter near the upper-east inner center with handsome close-set townhouses, enclosed small gardens and ordered stone paving; still urban, not empty suburban estates.
Density visibly and GRADUALLY decreases from tightly packed center through middle belt to rural edge. Outskirts: modest inexpensive low houses spaced further apart, vegetable gardens, a large open-air market with irregular canvas stalls near southern outer belt, barns, small orchards, water-filled RICE PADDIES clearly divided by thin levees and irrigated field rectangles, distinct dry plowed crop fields. Rural mixed gravel tracks and winding dirt paths. Do not omit rice paddies. Cultivated areas both in outer belt and beyond walls.
Road hierarchy: broad light stone main roads connecting four open gates and plaza, smaller cobbled streets through shop and wealthy zones, narrow alleys between urban blocks, gravel roads at transition, brown earth paths around poorer homes and fields. Practical connected walkable road network that is irregular and somewhat rectilinear, short diagonal connections and junctions, not a radial starburst, not circular concentric rings, not all streets terminating at building doors. Buildings face roads with meaningful clear access.
A modest irregular roughly rectangular stone town wall with four open gatehouses, does not interrupt density gradient: inside edges already rural; fields continue outside. A narrow winding canal/stream runs through eastern side with several little bridges, a copper-and-timber watermill, irrigation branches feeding fields. Northern gate opens toward forest trails.
Art direction: medieval timber-and-stone town blended with STEAMPUNK, varied slate and weathered terracotta rooftops, brass clockworks, copper piping on workshop roofs, modest boilers and chimney puffs, a few subdued teal resonance apparatus accents, warm ochre stone, charcoal roofing, muted green gardens and blue water. No modern buildings, no cars, no skyscrapers. Ornate but restrained cartographic craftsmanship, crisp readable roof footprints and street surfaces, delicate illustrative texture, warm parchment background, daylight clarity, no atmospheric fog obscuring map.
Labels: carefully typeset readable Korean map labels with slender leader lines where necessary, limited to these exact district/landmark labels: "에른하임", "분수 광장", "시청", "은행", "정비소", "상점가", "고급 주거지", "서민 주거지", "외곽 시장", "논·밭". Main title at top edge, other labels small and elegant without covering landmarks. Small north compass in corner. No extra invented district names, no coordinates, no gameplay HUD, no watermark.
This is a concept map, not an exact rendering of an existing coded layout. Strong composition and truly overhead mapped geography.
```


## 게임 반영 이력

2026-10-22 사용자 요청으로 2.4의 19세기 스팀펑크 제작 기준에 채택했다. 위 생성 당시의 중세 표현과 미반영 기록은 원본 이력이며 최신 구현 기준은 [시각 제작 기준](../Steampunk_Art_Direction.md)이다.
