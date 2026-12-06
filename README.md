<h1>Vulkan Practice</h1>
<hr/>
<br/>
<br/>
<p align="left">
This is the repository for practicing Vulkan. Vulkan can be tough, but with this repository, you will be able to learn what I have learned
in my journey.
</p>

<h3>Requirements:</h3>
<ol>
    <li>Vulkan SDK (Atleast version 1.4.309.0)</li>
    <li>Windows 10 or 11</li>
    <li>CMake (Atleast version 3.26)</li>
    <li>Microsoft Visual Studio 2022/2026 IDE</li>
</ol>

<br/>
<br/>
<br/>
<br/>

<h3>Instructions:</h3>
<ol>
    <li>Install Vulkan SDK and CMake if you haven't</li>
    <li>Clone the repository at your desired location in the computer.</li>
    <li>At the desired location, run this command <br/>
        <code>cmake -B build -S .</code> <br/>
        <code>cmake -S . -B build -G "Visual Studio 18 2026" -A x64</code>(if you are using Visual Studio 2026)<br/>
        This will create build folder at the desired location.</li>
    <li>Open the build folder and click on VulkanPractice.sln</li>
    <li>Now you can run the application in Release and Debug mode.</li>
</ol>
