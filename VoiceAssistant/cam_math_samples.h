#pragma once
static const char* camMathSample(unsigned page) {
  static const char* samples[]={
    R"(上行中文必须完整
\boxed{x\in(-\infty,-1]}
x^{n+1}+a_{i+1}=0
Fe^{3+}、SO_4^{2-}
下行中文不得被遮挡)",
    R"(分数与根式
\frac{x+1}{x-1}=2
\sqrt{x^2+1}\ge 1
\sum_{i=1}^{n}i=\frac{n(n+1)}{2}
\int_0^1 x^2 dx=\frac{1}{3})",
    R"(化学反应与电荷
\ce{2H2 + O2 -> 2H2O}
\ce{Ca(OH)2 + 2HCl -> CaCl2 + 2H2O}
\ce{Fe^{3+} + 3OH^- -> Fe(OH)3}
\ce{N2 + 3H2 <=> 2NH3}
上下行中文均需完整)",
    R"(# 函数与化学
**粗体需要实际加粗**
| 量 | 表达式 |
| --- | --- |
| 函数 | f(x)=x^2 |
| 离子 | SO_4^{2-} |
结尾中文保持完整)",
    R"(中文x²+y²=1
中文Fe³⁺、SO₄²⁻、NH₄⁺
原子²³⁵U、₉₂U
单位m·s⁻²、v⃗₀
繁體：函數、電荷、溫度
底部中文不得裁切)",
    R"(常见离子与分组
2OH^- + 2H^+ = 2H_2O
\ce{2OH^- + Ca^{2+} -> Ca(OH)2}
\ce{2NH4^+ + SO4^{2-} -> (NH4)2SO4}
\boxed{{a}\in(-\infty,-1]}
\(\{x\in\mathbb{R}\mid x^2\ge 0\}\)
下行中文完整)",
    R"(常用数学物理符号
\alpha\beta\gamma\delta\epsilon\theta\lambda\mu\pi\rho\sigma\phi\psi\omega
\Gamma\Delta\Theta\Lambda\Xi\Pi\Sigma\Phi\Psi\Omega
\mathbb{N}\subset\mathbb{Z}\subset\mathbb{Q}\subset\mathbb{R}\subset\mathbb{C}
\forall x\exists y: x\ne y
\nabla\cdot E=\rho/\epsilon
\partial f/\partial x, \hbar\omega
\oint\iint\iiint\propto\parallel\perp
\lfloor x\rfloor\lceil x\rceil\langle u,v\rangle
\sin x\cos x\ln x\lim_{n}a_n
\ce{H2O <=> H^+ + OH^-}
末行中文完整)",
    "\x03" "# 思考标题\n**思考强调**\n\n思考空行颜色一致\n2OH^-、SO_4^{2-}\n\n" "\x03" "正文颜色保持一致\n下行中文完整",
    R"(差商与小下标
```text
[f(x₁)-f(x₂)] / (x₁-x₂)
=1-x_1-x_2
```
2OH^-、SO_4^{2-}
下行中文保持完整)",
    R"(比较分式与无括号参数
由0<c<a<b，比较
\frac ab < \frac{a+c}{b+c}
\frac12 + \frac{x+1}2
\frac\alpha\beta，\dfrac a{b+c}
中文上下行保持完整)",
    R"(# 一级标题
## 二级标题
*斜体 italic* 与 **粗体**
~~删除线 strike~~
> 引用文字保持完整
> > 嵌套引用与换行
正文恢复正常。)",
    R"(化学方程与条件
\ce{2H2 + O2 -> 2H2O}
\ce{CaCO3}\xrightarrow{加热}\ce{CaO + CO2}\uparrow
\ce{Fe^{3+} + 3OH^- -> Fe(OH)3}\downarrow
\ce{SO4^{2-} + Ba^{2+} -> BaSO4}
\ce{N2 + 3H2 <=> 2NH3})",
    R"(分数方程与度数
\frac{x+1}{x-1}=\frac32
\frac{\sqrt3}{2}=\frac{1}{\sqrt{3}}
\frac{\frac12}{x+1}=\frac1{2x+2}
\left(x+1\right)^2=4
\theta=30^\circ，60^{\circ}
X\cdot Y≈“正确”)"
    ,R"(示 氧 氯：笔画完整
“双引号”‘单引号’ ≈≃≅
X·Y，X\cdot Y，√3
繁體：體學數電溫氣態
離子、濃度、鹽酸、氫氧化鈉
上下一行中文应完整)"    ,R"(\mathbb R = \mathbb{R}
\mathbb N, \mathbb Z, \mathbb Q
sin60° = sin60^{\circ}
幕布：笔画完整
*communicate with them about*
正常 English 字形保持一致)"

    ,R"(\lg 100=2, \log 10, \ln e
\frac{M}{N}=\frac{W+M}{N+1}
\frac{m}{n}, \frac{AB}{CD}
b^2-4ac, \mathbb R
中文和分数笔画完整)"
  };
  return page>=1 && page<=sizeof(samples)/sizeof(samples[0])?samples[page-1]:nullptr;
}
